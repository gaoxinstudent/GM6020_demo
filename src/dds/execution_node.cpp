/**
 * @file execution_node.cpp
 * @brief ExecutionNode 实现文件
 *
 * @date 2024
 * @author GM6020 Project
 */

#include "dds/execution_node.hpp"
#include <sys/time.h>
#include <chrono>
#include <iostream>

namespace gm6020 {
namespace dds {

//=============================================================================
// ExecutionNode 实现
//=============================================================================

ExecutionNode::ExecutionNode(const ExecutionNodeConfig& config)
    : DDSNode(DDSNodeConfig{
        .node_name = "ExecutionNode",
        .domain_id = 0,
        .reliability_kind = dds::core::policy::Reliability::RELIABLE,
        .durability_kind = dds::core::policy::Durability::VOLATILE,
        .heartbeat_interval_ms = 50,
        .reader_history_depth = 32,
        .writer_history_depth = 32
    })
    , config_(config)
    , running_(false)
    , motor_enabled_(false)
    , last_command_target_(0)
    , last_command_time_(0)
{
    std::cout << "[" << getName() << "] ExecutionNode constructed" << std::endl;
}

ExecutionNode::~ExecutionNode() {
    stop();
    std::cout << "[" << getName() << "] ExecutionNode destroyed" << std::endl;
}

bool ExecutionNode::initMotorManager() {
    // 创建 CAN 接口
    std::unique_ptr<ICanInterface> can_interface;

    if (config_.use_mock_can) {
        can_interface = CanFactory::createMock();
        std::cout << "[" << getName() << "] Using mock CAN interface" << std::endl;
    } else {
        can_interface = CanFactory::createSocketCan(config_.can_device);
        if (!can_interface) {
            std::cerr << "[" << getName() << "] Failed to create SocketCAN interface" << std::endl;
            return false;
        }
        std::cout << "[" << getName() << "] Created SocketCAN interface: "
                  << config_.can_device << std::endl;
    }

    // 创建电机管理器
    motor_manager_ = std::make_unique<MotorManager>(std::move(can_interface));

    // 初始化电机
    if (!motor_manager_->start(config_.motor_id)) {
        std::cerr << "[" << getName() << "] Failed to start motor "
                  << static_cast<int>(config_.motor_id) << std::endl;
        motor_manager_.reset();
        return false;
    }

    std::cout << "[" << getName() << "] Motor " << static_cast<int>(config_.motor_id)
              << " started" << std::endl;

    return true;
}

bool ExecutionNode::start() {
    if (running_.exchange(true)) {
        return false;
    }

    // 初始化电机管理器
    if (!initMotorManager()) {
        running_ = false;
        return false;
    }

    // 创建命令订阅者
    try {
        auto qos = qos::reliableReaderQos();
        cmd_sub_ = DDSSubscriber<MotorControlCmd>::create(
            *this, "motor_control_cmds",
            [this](const MotorControlCmd& cmd) { onCommand(cmd); }, qos);
        cmd_sub_->start();
        std::cout << "[" << getName() << "] Subscriber created for 'motor_control_cmds'" << std::endl;
    } catch (const DDSException& e) {
        std::cerr << "[" << getName() << "] Failed to create command subscriber: "
                  << e.what() << std::endl;
        running_ = false;
        return false;
    }

    // 创建状态发布者
    try {
        auto qos = qos::bestEffortWriterQos();
        state_pub_ = std::make_shared<DDSPublisher<MotorState>>(
            *this, "motor_states", qos);
        std::cout << "[" << getName() << "] Publisher created for 'motor_states'" << std::endl;
    } catch (const DDSException& e) {
        std::cerr << "[" << getName() << "] Failed to create state publisher: "
                  << e.what() << std::endl;
        cmd_sub_->stop();
        cmd_sub_.reset();
        running_ = false;
        return false;
    }

    // 启动命令处理线程
    command_thread_ = std::thread(&ExecutionNode::commandLoop, this);

    // 启动状态发布线程
    status_thread_ = std::thread(&ExecutionNode::statusLoop, this);

    std::cout << "[" << getName() << "] ExecutionNode started" << std::endl;
    return true;
}

void ExecutionNode::stop() {
    if (!running_.exchange(false)) {
        return;
    }

    // 停止订阅者
    if (cmd_sub_) {
        cmd_sub_->stop();
        cmd_sub_.reset();
    }

    // 停止线程
    if (command_thread_.joinable()) {
        command_thread_.join();
    }
    if (status_thread_.joinable()) {
        status_thread_.join();
    }

    // 禁用电机
    if (motor_manager_) {
        motor_manager_->stop(config_.motor_id);
        motor_manager_->stopAll();
    }

    // 清理发布者
    state_pub_.reset();
    motor_manager_.reset();

    std::cout << "[" << getName() << "] ExecutionNode stopped" << std::endl;
}

void ExecutionNode::onCommand(const MotorControlCmd& cmd) {
    if (cmd.motor_id != config_.motor_id) {
        return;  // 忽略不相关的电机命令
    }

    std::lock_guard<std::mutex> lock(command_mutex_);
    processCommand(cmd);
}

void ExecutionNode::processCommand(const MotorControlCmd& cmd) {
    // 更新命令时间
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    last_command_time_ = static_cast<uint64_t>(tv.tv_sec) * 1000000ULL + tv.tv_usec;

    // 处理使能/禁用
    if (cmd.enable != motor_enabled_) {
        if (cmd.enable) {
            motor_manager_->start(config_.motor_id);
            std::cout << "[" << getName() << "] Motor enabled" << std::endl;
        } else {
            motor_manager_->stop(config_.motor_id);
            std::cout << "[" << getName() << "] Motor disabled" << std::endl;
        }
        motor_enabled_ = cmd.enable;
    }

    // 处理位置模式
    if (cmd.position_mode && cmd.enable) {
        motor_manager_->setTargetPosition(config_.motor_id, cmd.target_position);
        last_command_target_ = cmd.target_position;
    } else if (cmd.enable) {
        // 电流模式
        motor_manager_->sendCurrent(config_.motor_id, cmd.target_value);
        last_command_target_ = cmd.target_value;
    }
}

void ExecutionNode::commandLoop() {
    std::cout << "[" << getName() << "] Command loop started" << std::endl;

    while (running_) {
        // 检查命令超时
        struct timeval tv;
        gettimeofday(&tv, nullptr);
        uint64_t now = static_cast<uint64_t>(tv.tv_sec) * 1000000ULL + tv.tv_usec;

        std::lock_guard<std::mutex> lock(command_mutex_);

        if (motor_enabled_) {
            uint64_t elapsed_ms = (now - last_command_time_) / 1000;
            if (elapsed_ms > config_.command_timeout_ms) {
                // 命令超时，停止电机
                std::cout << "[" << getName() << "] Command timeout, disabling motor" << std::endl;
                motor_manager_->stop(config_.motor_id);
                motor_enabled_ = false;
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    std::cout << "[" << getName() << "] Command loop finished" << std::endl;
}

void ExecutionNode::statusLoop() {
    std::cout << "[" << getName() << "] Status loop started" << std::endl;

    // 计算状态发布间隔
    uint32_t interval_ms = 1000 / config_.status_publish_rate_hz;

    while (running_) {
        publishMotorState();
        std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms));
    }

    std::cout << "[" << getName() << "] Status loop finished" << std::endl;
}

void ExecutionNode::publishMotorState() {
    if (!state_pub_ || !motor_manager_) {
        return;
    }

    MotorState state;
    if (motor_manager_->getState(config_.motor_id, state)) {
        state_pub_->publish(state);
    }
}

bool ExecutionNode::getMotorState(MotorState& state) const {
    if (!motor_manager_) {
        return false;
    }
    return motor_manager_->getState(config_.motor_id, state);
}

}  // namespace dds
}  // namespace gm6020
