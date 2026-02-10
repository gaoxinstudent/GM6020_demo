/**
 * @file pid_controller.hpp
 * @brief PID 控制器实现
 * @author GM6020 C++ Port
 * @date 2026-02-10
 */

#ifndef PID_CONTROLLER_HPP
#define PID_CONTROLLER_HPP

#include <cstddef>

namespace gm6020 {

/**
 * @brief PID 控制器类
 * @details 实现位置式 PID 控制算法，支持参数动态调整和输出限幅
 *
 * PID 算法: u(t) = Kp * e(t) + Ki * ∫e(t) dt + Kd * de(t)/dt
 *
 * 使用示例:
 * @code
 * PIDController pid(5.0, 0.1, 10.0, 16384, 5000);
 * double output = pid.update(target, feedback);
 * @endcode
 */
class PIDController {
public:
    /**
     * @brief 构造函数
     * @param kp 比例增益
     * @param ki 积分增益
     * @param kd 微分增益
     * @param max_output 输出最大值
     * @param max_integral 积分项最大值
     */
    PIDController(double kp = 0.0, double ki = 0.0, double kd = 0.0,
                  double max_output = 16384.0, double max_integral = 5000.0);

    /**
     * @brief 更新 PID 控制器
     * @param target 目标值
     * @param feedback 反馈值
     * @return 控制输出
     */
    double update(double target, double feedback);

    /**
     * @brief 重置控制器状态
     */
    void reset();

    /**
     * @brief 设置 PID 参数
     * @param kp 比例增益
     * @param ki 积分增益
     * @param kd 微分增益
     */
    void setGains(double kp, double ki, double kd);

    /**
     * @brief 设置输出限制
     * @param max_output 输出最大值
     * @param max_integral 积分项最大值
     */
    void setLimits(double max_output, double max_integral);

    /**
     * @brief 获取当前误差
     */
    double getLastError() const;

    /**
     * @brief 获取当前积分项
     */
    double getIntegral() const;

    /**
     * @brief 获取参数
     */
    void getGains(double& kp, double& ki, double& kd) const;

private:
    double kp_;
    double ki_;
    double kd_;
    double max_output_;
    double max_integral_;
    double integral_;
    double last_error_;
    double output_;
};

} // namespace gm6020

#endif // PID_CONTROLLER_HPP
