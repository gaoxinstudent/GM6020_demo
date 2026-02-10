/**
 * @file motor_manager.hpp
 * @brief 电机管理器
 * @details 管理多个 GM6020 电机的状态和控制
 * @author GM6020 C++ Port
 * @date 2026-02-10
 */

#ifndef MOTOR_MANAGER_HPP
#define MOTOR_MANAGER_HPP

#include "ican_interface.hpp"
#include "can_types.hpp"
#include "core/pid_controller.hpp"
#include <unordered_map>
#include <mutex>
#include <atomic>
#include <thread>
#include <vector>
#include <functional>

namespace gm6020 {

/**
 * @brief 电机管理器
 * @details 管理多个 GM6020 电机的状态接收、解析和控制
 *
 * GM6020 报文 ID:
 * - 反馈: 0x205-0x208 (ID 1-4), 0x209-0x20B (ID 5-7)
 * - 控制: 0x1FE (ID 1-4), 0x2FE (ID 5-7)
 */
class MotorManager {
public:
    /**
     * @brief 构造函数
     * @param can CAN 接口引用
     */
    explicit MotorManager(ICanInterface& can);

    ~MotorManager();

    // 禁止拷贝
    MotorManager(const MotorManager&) = delete;
    MotorManager& operator=(const MotorManager&) = delete;

    /**
     * @brief 启动接收指定电机的反馈
     * @param motor_id 电机 ID (1-7)
     * @return 成功返回 true
     */
    bool start(uint8_t motor_id);

    /**
     * @brief 停止指定电机
     * @param motor_id 电机 ID
     */
    void stop(uint8_t motor_id);

    /**
     * @brief 停止所有电机
     */
    void stopAll();

    /**
     * @brief 发送电流指令
     * @param motor_id 电机 ID (1-7)
     * @param current 电流值 (-16384 ~ 16384)
     * @return 发送成功返回 true
     */
    bool sendCurrent(uint8_t motor_id, int16_t current);

    /**
     * @brief 批量发送电流指令
     * @param currents 电流值映射 (motor_id -> current)
     * @return 全部发送成功返回 true
     */
    bool sendCurrentBatch(const std::unordered_map<uint8_t, int16_t>& currents);

    /**
     * @brief 获取电机状态
     * @param motor_id 电机 ID
     * @param state 输出参数，电机状态
     * @return 获取成功返回 true
     */
    bool getState(uint8_t motor_id, MotorState& state) const;

    /**
     * @brief 获取所有电机状态
     * @return 电机状态映射
     */
    std::unordered_map<uint8_t, MotorState> getAllStates() const;

    /**
     * @brief 设置电机零点偏移
     * @param motor_id 电机 ID
     */
    void setZeroOffset(uint8_t motor_id);

    /**
     * @brief 检查是否正在运行
     */
    bool isRunning() const;

    /**
     * @brief 设置接收回调
     * @param callback 每次收到反馈时调用的回调函数
     */
    void setReceiveCallback(std::function<void(uint8_t, const MotorState&)> callback);

    /**
     * @brief 启用/禁用位置闭环控制
     * @param enabled 是否启用
     * @param pid_params PID 参数 (kp, ki, kd)
     */
    void enablePositionControl(bool enabled, double kp = 5.0, double ki = 0.0, double kd = 10.0);

    /**
     * @brief 设置目标位置 (用于位置闭环)
     * @param motor_id 电机 ID
     * @param target_angle 目标角度 (多圈累计)
     */
    void setTargetPosition(uint8_t motor_id, int32_t target_angle);

private:
    /**
     * @brief 接收线程主函数
     */
    void receiveLoop();

    /**
     * @brief 解析 CAN 报文
     * @param msg CAN 报文
     * @param state 输出参数，电机状态
     * @return 解析成功返回 true
     */
    bool parseMessage(const CanMessage& msg, MotorState& state);

    /**
     * @brief 获取电机控制 ID
     */
    uint32_t getControlId(uint8_t motor_id) const;

    ICanInterface& can_;
    std::unordered_map<uint8_t, MotorState> states_;
    mutable std::mutex mutex_;

    std::atomic<bool> running_{false};
    std::thread receive_thread_;

    std::function<void(uint8_t, const MotorState&)> receive_callback_;

    // 位置闭环控制
    bool position_control_enabled_{false};
    std::unordered_map<uint8_t, int32_t> target_positions_;
    std::unordered_map<uint8_t, PIDController> pid_controllers_;
    std::mutex control_mutex_;

    // GM6020 协议常量
    static constexpr uint16_t ANGLE_RANGE = 8192;     // 角度范围
    static constexpr int16_t MAX_CURRENT = 16384;    // 最大电流
};

} // namespace gm6020

#endif // MOTOR_MANAGER_HPP
