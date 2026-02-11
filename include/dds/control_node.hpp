/**
 * @file control_node.hpp
 * @brief ControlNode 头文件
 *
 * DDS 控制节点：订阅鼠标事件，处理决策逻辑，发布电机控制命令
 *
 * @date 2024
 * @author GM6020 Project
 */

#ifndef CONTROL_NODE_HPP_
#define CONTROL_NODE_HPP_

#include "dds/dds_base.hpp"
#include "gm6020.hpp"
#include "core/pid_controller.hpp"
#include <memory>
#include <atomic>
#include <thread>
#include <chrono>
#include <unordered_map>
#include <iostream>
#include <mutex>

namespace gm6020 {
namespace dds {

/**
 * @brief ControlNode 配置
 */
struct ControlNodeConfig {
    uint8_t motor_id;                 // 控制的电机ID
    bool position_mode_enabled;       // 是否启用位置模式
    int32_t angle_limit_min;          // 最小角度限制
    int32_t angle_limit_max;          // 最大角度限制
    float position_kp;                // 位置环 P 参数
    float position_ki;                // 位置环 I 参数
    float position_kd;                // 位置环 D 参数
    int32_t current_limit;            // 电流限制
    bool invert_direction;            // 是否反转方向
    uint32_t control_period_ms;       // 控制周期 (毫秒)

    ControlNodeConfig()
        : motor_id(2)
        , position_mode_enabled(true)
        , angle_limit_min(-18000)
        , angle_limit_max(18000)
        , position_kp(80.0f)
        , position_ki(0.0f)
        , position_kd(5.0f)
        , current_limit(8000)
        , invert_direction(false)
        , control_period_ms(10)
    {}
};

/**
 * @brief 控制节点
 *
 * 职责：
 * - 订阅 mouse_events Topic
 * - 实现鼠标到电机角度的映射逻辑
 * - 运行 PID 位置控制器
 * - 发布 motor_control_cmds Topic
 */
class ControlNode : public DDSNode {
public:
    /**
     * @brief 构造函数
     * @param config 控制节点配置
     */
    explicit ControlNode(const ControlNodeConfig& config);

    /**
     * @brief 析构函数
     */
    ~ControlNode() override;

    // 禁止拷贝
    ControlNode(const ControlNode&) = delete;
    ControlNode& operator=(const ControlNode&) = delete;

    /**
     * @brief 启动节点
     */
    void start();

    /**
     * @brief 停止节点
     */
    void stop();

    /**
     * @brief 检查节点是否运行
     */
    bool isRunning() const { return running_; }

    /**
     * @brief 获取当前目标角度
     */
    int32_t getTargetPosition() const { return target_position_; }

    /**
     * @brief 获取当前电机位置
     */
    int32_t getCurrentPosition() const { return current_position_; }

    /**
     * @brief 获取节点配置
     */
    const ControlNodeConfig& getConfig() const { return config_; }

    /**
     * @brief 设置电机当前位置 (来自执行节点反馈)
     */
    void setMotorPosition(int32_t position);

    /**
     * @brief 启用/禁用位置控制模式
     */
    void enablePositionControl(bool enable);

    /**
     * @brief 清除目标位置
     */
    void resetTarget();

private:
    ControlNodeConfig config_;                              // 节点配置
    std::shared_ptr<DDSSubscriber<MouseEvent>> event_sub_; // 鼠标事件订阅者
    std::shared_ptr<DDSPublisher<MotorControlCmd>> cmd_pub_; // 命令发布者
    std::shared_ptr<DDSPublisher<SystemState>> status_pub_; // 状态发布者
    std::atomic<bool> running_;                             // 运行标志
    std::atomic<bool> position_mode_;                      // 位置模式
    std::atomic<int32_t> target_position_;                // 目标位置
    std::atomic<int32_t> current_position_;                // 当前位置
    std::atomic<int32_t> last_mouse_x_;                   // 上次鼠标X位置
    std::atomic<int32_t> pending_delta_;                   // 待处理的鼠标增量
    PIDController position_pid_;                            // 位置PID控制器
    std::thread control_thread_;                           // 控制线程
    std::mutex target_mutex_;                             // 目标位置互斥锁

    /**
     * @brief 鼠标事件回调
     */
    void onMouseEvent(const MouseEvent& event);

    /**
     * @brief 控制循环线程
     */
    void controlLoop();

    /**
     * @brief 检查角度限制
     */
    int32_t clampAngle(int32_t angle) const;

    /**
     * @brief 初始化 PID 控制器
     */
    void initPID();

    /**
     * @brief 发布控制命令
     * @param enable 是否使能电机
     * @param current 输出电流
     */
    void publishCommand(bool enable, int32_t current);

    /**
     * @brief 发布系统状态
     */
    void publishStatus();
};

}  // namespace dds
}  // namespace gm6020

#endif  // CONTROL_NODE_HPP_
