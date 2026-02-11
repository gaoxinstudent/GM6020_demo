/**
 * @file control_node.cpp
 * @brief ControlNode 实现
 *
 * 职责：订阅鼠标事件 → 计算目标位置 → 发布电机控制命令
 *
 * @date 2024
 */

#include "dds/control_node.hpp"
#include <sys/time.h>

namespace gm6020 {
namespace dds {

ControlNode::ControlNode(const ControlNodeConfig& config)
    : DDSNode(DDSConfig("ControlNode", 0))
    , config_(config)
    , running_(false)
    , target_position_(0)
    , last_target_position_(0)
{
    // PID 由 MotorManager 处理，此节点仅做位置指令转换
}

ControlNode::~ControlNode() {
    stop();
}

void ControlNode::start() {
    if (running_.exchange(true)) return;

    // 创建 DDS 订阅者（订阅鼠标事件）
    try {
        mouse_subscriber_ = std::make_unique<Subscriber<MouseEventDDS>>(
            *this,
            config_.mouse_topic_name,
            [this](const MouseEventDDS& event) { onMouseEvent(event); },
            qos::bestEffortReader()
        );
        mouse_subscriber_->start();

        // 创建 DDS 发布者（发布控制命令）
        cmd_publisher_ = std::make_unique<Publisher<MotorControlCmd>>(
            *this, config_.cmd_topic_name, qos::bestEffortWriter());
    } catch (const ::dds::core::Exception& e) {
        std::cerr << "ControlNode DDS 错误: " << e.what() << std::endl;
        running_ = false;
        return;
    }

    control_thread_ = std::thread(&ControlNode::controlLoop, this);
}

void ControlNode::stop() {
    if (!running_.exchange(false)) return;
    if (control_thread_.joinable()) {
        control_thread_.join();
    }
    if (mouse_subscriber_) {
        mouse_subscriber_->stop();
        mouse_subscriber_.reset();
    }
    cmd_publisher_.reset();
}

void ControlNode::setMouseEventCallback(std::function<void(const MouseEventDDS&)> callback) {
    mouse_callback_ = callback;
}

void ControlNode::setCommandCallback(std::function<void(const MotorControlCmd&)> callback) {
    cmd_callback_ = callback;
}

void ControlNode::onMouseEvent(const MouseEventDDS& event) {
    // std::cout << "[ControlNode] 收到事件: type=" << static_cast<int>(event.type())
    //           << " wheel=" << event.wheel() << std::endl;

    if (event.type() == MOUSE_EVENT_WHEEL) {
        // 滚轮调整目标位置（每格 50 = 0.5度）
        updateTargetPosition(event.wheel() * 50);
    }

    // 调用本地回调
    if (mouse_callback_) {
        mouse_callback_(event);
    }
}

void ControlNode::updateTargetPosition(int32_t delta) {
    std::lock_guard<std::mutex> lock(target_mutex_);
    int32_t new_target = target_position_ + delta;
    new_target = clampAngle(new_target);
    target_position_ = new_target;
}

int32_t ControlNode::clampAngle(int32_t angle) const {
    if (angle < config_.angle_limit_min) return config_.angle_limit_min;
    if (angle > config_.angle_limit_max) return config_.angle_limit_max;
    return angle;
}

void ControlNode::controlLoop() {
    struct timeval tv;

    while (running_) {
        // 检查目标位置是否变化
        int32_t current_target = target_position_.load();
        if (current_target != last_target_position_) {
            // 发布控制命令
            MotorControlCmd cmd;
            gettimeofday(&tv, nullptr);
            cmd.timestamp(static_cast<uint64_t>(tv.tv_sec) * 1000000ULL + tv.tv_usec);
            cmd.motor_id(config_.motor_id);
            cmd.target_position(current_target);
            cmd.kp(config_.position_kp);
            cmd.ki(config_.position_ki);
            cmd.kd(config_.position_kd);
            cmd.position_mode(true);

            if (cmd_publisher_) {
                cmd_publisher_->publish(cmd);
            }

            // 调用本地回调
            if (cmd_callback_) {
                cmd_callback_(cmd);
            }

            last_target_position_ = current_target;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

}  // namespace dds
}  // namespace gm6020
