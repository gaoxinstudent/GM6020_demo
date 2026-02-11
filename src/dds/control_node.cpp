/**
 * @file control_node.cpp
 * @brief ControlNode 实现文件
 *
 * @date 2024
 * @author GM6020 Project
 */

#include "dds/control_node.hpp"
#include <iostream>
#include <cmath>

namespace gm6020 {
namespace dds {

//=============================================================================
// ControlNode 实现
//=============================================================================

ControlNode::ControlNode(const ControlNodeConfig& config)
    : DDSNode(DDSNodeConfig{
        .node_name = "ControlNode",
        .domain_id = 0,
        .reliability_kind = dds::core::policy::Reliability::RELIABLE,
        .durability_kind = dds::core::policy::Durability::VOLATILE,
        .heartbeat_interval_ms = 50,
        .reader_history_depth = 32,
        .writer_history_depth = 16
    })
    , config_(config)
    , running_(false)
    , position_mode_(config.position_mode_enabled)
    , target_position_(0)
    , current_position_(0)
    , last_mouse_x_(0)
    , pending_delta_(0)
    , position_pid_()
{
    initPID();
    std::cout << "[" << getName() << "] ControlNode constructed" << std::endl;
}

ControlNode::~ControlNode() {
    stop();
    std::cout << "[" << getName() << "] ControlNode destroyed" << std::endl;
}

void ControlNode::initPID() {
    // 配置位置环 PID
    position_pid_.setGains(config_.position_kp, config_.position_ki, config_.position_kd);
    position_pid_.setLimits(-config_.current_limit, config_.current_limit);
    position_pid_.reset();
}

void ControlNode::start() {
    if (running_.exchange(true)) {
        return;
    }

    // 创建鼠标事件订阅者
    try {
        auto qos = qos::bestEffortReaderQos();
        event_sub_ = DDSSubscriber<MouseEvent>::create(
            *this, "mouse_events",
            [this](const MouseEvent& event) { onMouseEvent(event); }, qos);
        event_sub_->start();
        std::cout << "[" << getName() << "] Subscriber created for 'mouse_events'" << std::endl;
    } catch (const DDSException& e) {
        std::cerr << "[" << getName() << "] Failed to create subscriber: "
                  << e.what() << std::endl;
        running_ = false;
        return;
    }

    // 创建控制命令发布者
    try {
        auto qos = qos::reliableWriterQos();
        cmd_pub_ = std::make_shared<DDSPublisher<MotorControlCmd>>(
            *this, "motor_control_cmds", qos);
        std::cout << "[" << getName() << "] Publisher created for 'motor_control_cmds'" << std::endl;
    } catch (const DDSException& e) {
        std::cerr << "[" << getName() << "] Failed to create command publisher: "
                  << e.what() << std::endl;
        event_sub_->stop();
        event_sub_.reset();
        running_ = false;
        return;
    }

    // 创建状态发布者
    try {
        status_pub_ = std::make_shared<DDSPublisher<SystemState>>(
            *this, "system_state");
        std::cout << "[" << getName() << "] Publisher created for 'system_state'" << std::endl;
    } catch (const DDSException& e) {
        std::cerr << "[" << getName() << "] Failed to create status publisher: "
                  << e.what() << std::endl;
    }

    // 启动控制循环
    control_thread_ = std::thread(&ControlNode::controlLoop, this);

    std::cout << "[" << getName() << "] ControlNode started" << std::endl;
}

void ControlNode::stop() {
    if (!running_.exchange(false)) {
        return;
    }

    // 停止订阅者
    if (event_sub_) {
        event_sub_->stop();
        event_sub_.reset();
    }

    // 停止控制线程
    if (control_thread_.joinable()) {
        control_thread_.join();
    }

    // 发布停止命令
    publishCommand(false, 0);

    // 清理发布者
    cmd_pub_.reset();
    status_pub_.reset();

    std::cout << "[" << getName() << "] ControlNode stopped" << std::endl;
}

void ControlNode::onMouseEvent(const MouseEvent& event) {
    if (!position_mode_) {
        return;
    }

    std::lock_guard<std::mutex> lock(target_mutex_);

    switch (event.type) {
    case MouseEventType::MOTION:
        // 鼠标移动映射到角度变化
        {
            int32_t delta = event.dx;
            if (config_.invert_direction) {
                delta = -delta;
            }
            // 缩放因子：鼠标移动转换为角度 (可调整)
            const float scale_factor = 50.0f;  // 1 像素 = 0.5 度
            int32_t angle_delta = static_cast<int32_t>(delta * scale_factor);
            int32_t new_target = clampAngle(target_position_ + angle_delta);
            target_position_ = new_target;
        }
        break;

    case MouseEventType::BUTTON_PRESS:
        // 左键按下使能电机
        if (event.button == MouseButton::LEFT) {
            publishCommand(true, 0);
            publishStatus();
        }
        break;

    case MouseEventType::BUTTON_RELEASE:
        // 左键释放禁用电机
        if (event.button == MouseButton::LEFT) {
            publishCommand(false, 0);
            publishStatus();
        }
        break;

    case MouseEventType::WHEEL:
        // 滚轮微调角度
        {
            int32_t wheel_delta = event.wheel * 100;  // 滚轮一格 = 1 度
            int32_t new_target = clampAngle(target_position_ + wheel_delta);
            target_position_ = new_target;
        }
        break;

    default:
        break;
    }
}

void ControlNode::controlLoop() {
    std::cout << "[" << getName() << "] Control loop started" << std::endl;

    while (running_) {
        if (position_mode_) {
            std::lock_guard<std::mutex> lock(target_mutex_);

            // 读取当前位置
            int32_t current = current_position_.load();
            int32_t target = target_position_;

            // 计算 PID 输出
            int32_t pid_output = position_pid_.update(static_cast<float>(target),
                                                      static_cast<float>(current));

            // 发布控制命令
            publishCommand(true, pid_output);
        }

        // 按控制周期休眠
        std::this_thread::sleep_for(std::chrono::milliseconds(config_.control_period_ms));
    }

    // 确保发送停止命令
    publishCommand(false, 0);

    std::cout << "[" << getName() << "] Control loop finished" << std::endl;
}

int32_t ControlNode::clampAngle(int32_t angle) const {
    if (angle < config_.angle_limit_min) {
        return config_.angle_limit_min;
    }
    if (angle > config_.angle_limit_max) {
        return config_.angle_limit_max;
    }
    return angle;
}

void ControlNode::publishCommand(bool enable, int32_t current) {
    if (!cmd_pub_) {
        return;
    }

    MotorControlCmd cmd;
    cmd.motor_id = config_.motor_id;
    cmd.mode = ControlMode::POSITION_MODE;
    cmd.target_value = current;
    cmd.enable = enable;
    cmd.position_mode = true;
    cmd.target_position = target_position_.load();

    cmd_pub_->publish(cmd);
}

void ControlNode::publishStatus() {
    if (!status_pub_) {
        return;
    }

    SystemState state;
    state.status = running_ ? SystemStatus::RUNNING : SystemStatus::READY;
    state.active_motors = 1;  // 简化的状态报告
    state.timestamp = 0;  // TODO: 添加时间戳
    state.message = position_mode_ ? "Position mode" : "Current mode";

    status_pub_->publish(state);
}

void ControlNode::setMotorPosition(int32_t position) {
    current_position_ = position;
}

void ControlNode::enablePositionControl(bool enable) {
    position_mode_ = enable;
    if (!enable) {
        resetTarget();
    }
}

void ControlNode::resetTarget() {
    std::lock_guard<std::mutex> lock(target_mutex_);
    target_position_ = 0;
    position_pid_.reset();
}

}  // namespace dds
}  // namespace gm6020
