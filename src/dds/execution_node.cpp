/**
 * @file execution_node.cpp
 * @brief ExecutionNode 实现
 *
 * @date 2024
 */

#include "dds/execution_node.hpp"
#include "ican_interface.hpp"
#include <chrono>

namespace gm6020 {
namespace dds {

ExecutionNode::ExecutionNode(const ExecutionNodeConfig& config)
    : DDSNode(DDSConfig("ExecutionNode", 0))
    , config_(config)
    , running_(false)
    , last_command_target_(0)
    , last_command_current_(0)
{
    // 使用 CanFactory 创建 CAN 接口
    if (config_.use_mock_can) {
        can_interface_ = CanFactory::createMock();
    } else {
        can_interface_ = CanFactory::createSocketCan();
    }

    if (can_interface_) {
        CanConfig can_config;
        can_config.channel = config_.can_interface;
        can_config.bitrate = 1000000;
        can_config.loopback = config_.use_mock_can;
        can_interface_->init(can_config);
    }

    motor_manager_ = std::make_unique<MotorManager>(*can_interface_);
}

ExecutionNode::~ExecutionNode() {
    stop();
}

bool ExecutionNode::start() {
    if (running_.exchange(true)) return false;

    // 启动电机管理器
    if (!motor_manager_->start(config_.motor_id)) {
        running_ = false;
        return false;
    }

    // 设置状态回调
    motor_manager_->setReceiveCallback(
        [this](uint8_t id, const MotorState& state) {
            onMotorStateUpdate(id, state);
        }
    );

    // 启用位置环控制
    motor_manager_->enablePositionControl(
        config_.motor_id,
        config_.position_kp,
        config_.position_ki,
        config_.position_kd
    );

    // 创建 DDS 订阅者（订阅控制命令）
    try {
        cmd_subscriber_ = std::make_unique<Subscriber<MotorControlCmd>>(
            *this,
            "gm6020/motor_cmds",
            [this](const MotorControlCmd& cmd) { onMotorCommand(cmd); },
            qos::bestEffortReader()
        );
        cmd_subscriber_->start();
    } catch (const ::dds::core::Exception& e) {
        std::cerr << "ExecutionNode DDS 错误: " << e.what() << std::endl;
        running_ = false;
        return false;
    }

    execution_thread_ = std::thread(&ExecutionNode::executionLoop, this);
    return true;
}

void ExecutionNode::stop() {
    if (!running_.exchange(false)) return;

    // 先停止 DDS 订阅
    if (cmd_subscriber_) {
        cmd_subscriber_->stop();
        cmd_subscriber_.reset();
    }

    if (execution_thread_.joinable()) {
        execution_thread_.join();
    }
    motor_manager_->stopAll();
    if (can_interface_) {
        can_interface_->shutdown();
    }
}

void ExecutionNode::onMotorCommand(const MotorControlCmd& cmd) {
    if (cmd.motor_id() != config_.motor_id) {
        return;  // 不是发给我们的命令
    }

    std::cout << "[Execution] 收到命令: 目标=" << cmd.target_position()
              << " kp=" << cmd.kp() << " ki=" << cmd.ki() << " kd=" << cmd.kd() << std::endl;

    // 更新目标位置
    last_command_target_ = cmd.target_position();

    // 应用 PID 参数（如果提供了新的值）
    if (cmd.kp() > 0 || cmd.ki() > 0 || cmd.kd() > 0) {
        std::cout << "[Execution] 更新 PID: kp=" << cmd.kp() << " ki=" << cmd.ki() << " kd=" << cmd.kd() << std::endl;
        motor_manager_->enablePositionControl(
            config_.motor_id,
            cmd.kp(),
            cmd.ki(),
            cmd.kd()
        );
    }

    // 发送目标位置
    std::cout << "[Execution] 发送目标位置: " << cmd.target_position() << std::endl;
    motor_manager_->setTargetPosition(config_.motor_id, cmd.target_position());

    // 调用本地回调
    if (cmd_callback_) {
        cmd_callback_(cmd);
    }
}

void ExecutionNode::executionLoop() {
    while (running_) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

void ExecutionNode::onMotorStateUpdate(uint8_t motor_id, const MotorState& state) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    current_state_ = state;
    (void)motor_id;
}

MotorState ExecutionNode::getMotorState() const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return current_state_;
}

void ExecutionNode::sendCurrent(int16_t current) {
    if (motor_manager_) {
        motor_manager_->sendCurrent(config_.motor_id, current);
    }
}

void ExecutionNode::setZeroOffset() {
    if (motor_manager_) {
        motor_manager_->setZeroOffset(config_.motor_id);
    }
}

}  // namespace dds
}  // namespace gm6020
