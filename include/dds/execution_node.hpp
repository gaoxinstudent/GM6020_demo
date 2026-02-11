/**
 * @file execution_node.hpp
 * @brief ExecutionNode 头文件
 *
 * DDS 执行节点：订阅电机控制命令，通过 CAN 发送指令，发布电机状态反馈
 *
 * @date 2024
 * @author GM6020 Project
 */

#ifndef EXECUTION_NODE_HPP_
#define EXECUTION_NODE_HPP_

#include "dds/dds_base.hpp"
#include "gm6020.hpp"
#include "motor/motor_manager.hpp"
#include "can/can_factory.hpp"
#include <memory>
#include <atomic>
#include <thread>
#include <chrono>
#include <iostream>
#include <mutex>

namespace gm6020 {
namespace dds {

/**
 * @brief ExecutionNode 配置
 */
struct ExecutionNodeConfig {
    uint8_t motor_id;                 // 控制的电机ID
    bool use_mock_can;                // 使用 Mock CAN (测试用)
    std::string can_device;           // CAN 设备路径
    uint32_t command_timeout_ms;      // 命令超时时间
    uint32_t status_publish_rate_hz;  // 状态发布频率

    ExecutionNodeConfig()
        : motor_id(2)
        , use_mock_can(false)
        , can_device("can0")
        , command_timeout_ms(100)
        , status_publish_rate_hz(100)
    {}
};

/**
 * @brief 执行节点
 *
 * 职责：
 * - 订阅 motor_control_cmds Topic
 * - 通过 MotorManager 发送 CAN 命令
 * - 订阅电机状态反馈
 * - 发布 motor_states Topic
 */
class ExecutionNode : public DDSNode {
public:
    /**
     * @brief 构造函数
     * @param config 执行节点配置
     */
    explicit ExecutionNode(const ExecutionNodeConfig& config);

    /**
     * @brief 析构函数
     */
    ~ExecutionNode() override;

    // 禁止拷贝
    ExecutionNode(const ExecutionNode&) = delete;
    ExecutionNode& operator=(const ExecutionNode&) = delete;

    /**
     * @brief 启动节点
     * @return true 启动成功
     */
    bool start();

    /**
     * @brief 停止节点
     */
    void stop();

    /**
     * @brief 检查节点是否运行
     */
    bool isRunning() const { return running_; }

    /**
     * @brief 获取电机状态
     */
    bool getMotorState(MotorState& state) const;

    /**
     * @brief 获取节点配置
     */
    const ExecutionNodeConfig& getConfig() const { return config_; }

    /**
     * @brief 检查电机是否使能
     */
    bool isMotorEnabled() const { return motor_enabled_; }

private:
    ExecutionNodeConfig config_;                                 // 节点配置
    std::shared_ptr<DDSSubscriber<MotorControlCmd>> cmd_sub_;  // 命令订阅者
    std::shared_ptr<DDSPublisher<MotorState>> state_pub_;      // 状态发布者
    std::unique_ptr<MotorManager> motor_manager_;                // 电机管理器
    std::atomic<bool> running_;                                 // 运行标志
    std::atomic<bool> motor_enabled_;                           // 电机使能状态
    std::atomic<int32_t> last_command_target_;                 // 上次命令目标值
    uint64_t last_command_time_;                                // 上次命令时间
    std::mutex command_mutex_;                                   // 命令互斥锁
    std::thread command_thread_;                                 // 命令处理线程
    std::thread status_thread_;                                  // 状态发布线程

    /**
     * @brief 命令回调
     */
    void onCommand(const MotorControlCmd& cmd);

    /**
     * @brief 命令处理线程
     */
    void commandLoop();

    /**
     * @brief 状态发布线程
     */
    void statusLoop();

    /**
     * @brief 初始化电机管理器
     * @return true 初始化成功
     */
    bool initMotorManager();

    /**
     * @brief 处理控制命令
     */
    void processCommand(const MotorControlCmd& cmd);

    /**
     * @brief 发布电机状态
     */
    void publishMotorState();
};

}  // namespace dds
}  // namespace gm6020

#endif  // EXECUTION_NODE_HPP_
