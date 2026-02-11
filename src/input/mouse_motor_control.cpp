/**
 * @file mouse_motor_control.cpp
 * @brief 鼠标控制电机实现
 * @author GM6020 C++ Port
 * @date 2026-02-10
 */

#include "input/mouse_motor_control.hpp"
#include <iostream>
#include <thread>
#include <chrono>
#include <cmath>

namespace gm6020 {

MouseMotorControl::MouseMotorControl(ICanInterface& can, uint8_t motor_id)
    : can_(can)
    , motor_id_(motor_id)
    , mouse_()
    , motor_manager_(can)
    , target_angle_(0)
    , direction_(1)
    , running_(false)
    , position_control_enabled_(true)
    , last_target_angle_0_1deg_(0) {}

MouseMotorControl::~MouseMotorControl() {
    stop();
}

bool MouseMotorControl::init() {
    // 初始化鼠标（自动检测）
    std::cout << "正在初始化鼠标..." << std::endl;
    if (!mouse_.open()) {
        std::cerr << "错误: 鼠标初始化失败 - " << mouse_.getLastError() << std::endl;
        return false;
    }
    std::cout << "鼠标已连接: " << mouse_.getDevicePath() << std::endl;

    // 设置鼠标事件回调
    mouse_.setCallback([this](const MouseEvent& event) {
        onMouseEvent(event);
    });

    // 启动电机
    std::cout << "正在启动电机 " << (int)motor_id_ << "..." << std::endl;
    if (!motor_manager_.start(motor_id_)) {
        std::cerr << "错误: 电机启动失败" << std::endl;
        return false;
    }

    // 启用位置环控制
    motor_manager_.enablePositionControl(true, config_.kp, config_.ki, config_.kd);
    motor_manager_.setTargetPosition(motor_id_, 0);

    running_ = true;
    return true;
}

void MouseMotorControl::run() {
    if (!running_) {
        return;
    }

    std::cout << "========================================" << std::endl;
    std::cout << "    鼠标控制电机 - 位置环模式" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "操作说明:" << std::endl;
    std::cout << "  移动鼠标: 控制电机旋转" << std::endl;
    std::cout << "  滚轮向上: 增加目标角度 (+" << config_.angle_per_wheel << "度)" << std::endl;
    std::cout << "  滚轮向下: 减少目标角度 (-" << config_.angle_per_wheel << "度)" << std::endl;
    std::cout << "  左键/右键: 切换旋转方向" << std::endl;
    std::cout << "  角度范围: " << config_.min_angle << " ~ " << config_.max_angle << " 度" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;

    std::cout << "目标角度: 0.0° | 方向: 正向 | 电机角度: 0°" << std::endl;

    while (running_) {
        // 处理鼠标事件（非阻塞）
        MouseEvent event;
        while (mouse_.pollEvent(event)) {
            // 事件在回调中处理，这里只用于触发回调
        }

        // 检查目标角度变化，更新电机
        int32_t current_target = target_angle_.load();

        // 只在目标角度变化时更新电机
        if (current_target != last_target_angle_0_1deg_) {
            // 转换为实际角度值（度）
            double target_deg = current_target / 10.0;
            motor_manager_.setTargetPosition(motor_id_, static_cast<int32_t>(target_deg * 100)); // 转为内部单位
            last_target_angle_0_1deg_ = current_target;

            // 打印状态
            MotorState state;
            if (motor_manager_.getState(motor_id_, state)) {
                std::cout << "\r目标角度: " << target_deg << "° | "
                          << "方向: " << (direction_ > 0 ? "正向" : "反向") << " | "
                          << "电机: " << (state.total_angle / 100.0) << "°    " << std::flush;
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    // 停止电机
    motor_manager_.stop(motor_id_);
    mouse_.close();

    std::cout << std::endl << "程序已停止。" << std::endl;
}

void MouseMotorControl::stop() {
    running_ = false;
    motor_manager_.stopAll();
}

void MouseMotorControl::setConfig(const MouseMotorConfig& config) {
    config_ = config;
    clampAngle();
}

int32_t MouseMotorControl::getTargetAngle() const {
    return target_angle_.load() / 10;  // 转为度
}

bool MouseMotorControl::getMotorState(MotorState& state) const {
    return motor_manager_.getState(motor_id_, state);
}

void MouseMotorControl::enablePositionControl(bool enable) {
    position_control_enabled_ = enable;
    motor_manager_.enablePositionControl(enable, config_.kp, config_.ki, config_.kd);
}

bool MouseMotorControl::isRunning() const {
    return running_.load();
}

void MouseMotorControl::onMouseEvent(const MouseEvent& event) {
    if (!running_) return;

    switch (event.type) {
        case MouseEventType::MOTION:
            // 移动鼠标改变目标角度
            if (event.dx != 0 || event.dy != 0) {
                int32_t delta = static_cast<int32_t>(
                    (event.dx * config_.angle_per_dx + event.dy * config_.angle_per_dy) * 10);
                updateTargetAngle(delta);
            }
            break;

        case MouseEventType::WHEEL:
            // 滚轮调整角度
            if (event.wheel != 0) {
                int32_t delta = static_cast<int32_t>(event.wheel * config_.angle_per_wheel * 10);
                updateTargetAngle(delta);
            }
            break;

        case MouseEventType::BUTTON_PRESS:
            // 左右键切换方向
            if (event.button == MouseButton::LEFT || event.button == MouseButton::RIGHT) {
                reverseDirection();
            }
            break;

        default:
            break;
    }
}

void MouseMotorControl::updateTargetAngle(int32_t delta) {
    int32_t new_angle = target_angle_.load() + delta * direction_;
    target_angle_.store(new_angle);
    clampAngle();
}

void MouseMotorControl::reverseDirection() {
    direction_ = -direction_;
    std::cout << "\n[方向切换] " << (direction_ > 0 ? "正向" : "反向") << std::endl;
}

void MouseMotorControl::clampAngle() {
    int32_t current = target_angle_.load();
    int32_t min_0_1deg = config_.min_angle * 10;
    int32_t max_0_1deg = config_.max_angle * 10;

    if (current < min_0_1deg) {
        target_angle_.store(min_0_1deg);
    } else if (current > max_0_1deg) {
        target_angle_.store(max_0_1deg);
    }
}

} // namespace gm6020
