/**
 * @file pid_controller.cpp
 * @brief PID 控制器实现
 * @author GM6020 C++ Port
 * @date 2026-02-10
 */

#include "pid_controller.hpp"
#include <algorithm>
#include <cmath>

namespace gm6020 {

PIDController::PIDController(double kp, double ki, double kd,
                             double max_output, double max_integral)
    : kp_(kp), ki_(ki), kd_(kd),
      max_output_(max_output), max_integral_(max_integral),
      integral_(0.0), last_error_(0.0), output_(0.0) {}

double PIDController::update(double target, double feedback) {
    // 计算误差
    double error = target - feedback;

    // 积分项 (带限幅)
    integral_ += error;
    integral_ = std::clamp(integral_, -max_integral_, max_integral_);

    // 微分项
    double derivative = error - last_error_;

    // PID 输出
    output_ = kp_ * error + ki_ * integral_ + kd_ * derivative;

    // 输出限幅
    output_ = std::clamp(output_, -max_output_, max_output_);

    // 保存误差供下一次使用
    last_error_ = error;

    return output_;
}

void PIDController::reset() {
    integral_ = 0.0;
    last_error_ = 0.0;
    output_ = 0.0;
}

void PIDController::setGains(double kp, double ki, double kd) {
    kp_ = kp;
    ki_ = ki;
    kd_ = kd;
}

void PIDController::setLimits(double max_output, double max_integral) {
    max_output_ = max_output;
    max_integral_ = max_integral;
}

double PIDController::getLastError() const {
    return last_error_;
}

double PIDController::getIntegral() const {
    return integral_;
}

void PIDController::getGains(double& kp, double& ki, double& kd) const {
    kp = kp_;
    ki = ki_;
    kd = kd_;
}

} // namespace gm6020
