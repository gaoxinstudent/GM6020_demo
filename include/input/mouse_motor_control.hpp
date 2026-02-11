/**
 * @file mouse_motor_control.hpp
 * @brief 鼠标控制电机模块
 * @author GM6020 C++ Port
 * @date 2026-02-10
 */

#ifndef MOUSE_MOTOR_CONTROL_HPP
#define MOUSE_MOTOR_CONTROL_HPP

#include "input/mouse_input.hpp"
#include "motor/motor_manager.hpp"
#include <atomic>

namespace gm6020 {

/**
 * @brief 鼠标控制电机配置
 */
struct MouseMotorConfig {
    // 角度限制
    int32_t min_angle = -180;   // 最小角度（度）
    int32_t max_angle = 180;     // 最大角度（度）

    // 鼠标灵敏度
    double angle_per_dx = 1.0;   // 每单位dx对应的角度
    double angle_per_dy = 1.0;   // 每单位dy对应的角度

    // 滚轮灵敏度（度/单位）
    double angle_per_wheel = 15.0;

    // PID 参数
    double kp = 5.0;
    double ki = 0.0;
    double kd = 10.0;
    int16_t max_current = 3000;
};

/**
 * @brief 鼠标控制电机类
 */
class MouseMotorControl {
public:
    MouseMotorControl(ICanInterface& can, uint8_t motor_id = 1);
    ~MouseMotorControl();

    // 禁止拷贝
    MouseMotorControl(const MouseMotorControl&) = delete;
    MouseMotorControl& operator=(const MouseMotorControl&) = delete;

    /**
     * @brief 初始化
     */
    bool init();

    /**
     * @brief 运行控制循环
     */
    void run();

    /**
     * @brief 停止
     */
    void stop();

    /**
     * @brief 设置配置
     */
    void setConfig(const MouseMotorConfig& config);

    /**
     * @brief 获取当前目标角度
     */
    int32_t getTargetAngle() const;

    /**
     * @brief 获取当前电机状态
     */
    bool getMotorState(MotorState& state) const;

    /**
     * @brief 设置是否启用位置环控制
     */
    void enablePositionControl(bool enable);

    /**
     * @brief 检查是否正在运行
     */
    bool isRunning() const;

private:
    void onMouseEvent(const MouseEvent& event);
    void updateTargetAngle(int32_t delta);
    void reverseDirection();
    void clampAngle();

    ICanInterface& can_;
    uint8_t motor_id_;
    MouseInput mouse_;
    MotorManager motor_manager_;

    MouseMotorConfig config_;
    std::atomic<int32_t> target_angle_;  // 目标角度（0.1度单位）
    std::atomic<int32_t> direction_;     // 1: 正向, -1: 反向
    std::atomic<bool> running_;
    std::atomic<bool> position_control_enabled_;

    // 缓存上一次的状态
    int32_t last_target_angle_0_1deg_;  // 0.1度单位
};

} // namespace gm6020

#endif // MOUSE_MOTOR_CONTROL_HPP
