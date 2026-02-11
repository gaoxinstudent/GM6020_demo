/**
 * @file motor_manager.cpp
 * @brief 电机管理器实现
 * @author GM6020 C++ Port
 * @date 2026-02-10
 */

#include "motor_manager.hpp"
#include "core/pid_controller.hpp"
#include <algorithm>
#include <cstring>

namespace gm6020 {

MotorManager::MotorManager(ICanInterface& can)
    : can_(can) {}

MotorManager::~MotorManager() {
    stopAll();
}

bool MotorManager::start(uint8_t motor_id) {
    if (motor_id < 1 || motor_id > 7) {
        return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    // 初始化电机状态
    if (states_.find(motor_id) == states_.end()) {
        states_[motor_id] = MotorState(motor_id);
    }

    // 启动接收线程
    if (!running_) {
        running_ = true;
        receive_thread_ = std::thread(&MotorManager::receiveLoop, this);
    }

    return true;
}

void MotorManager::stop(uint8_t motor_id) {
    // 发送 0 电流停止电机
    sendCurrent(motor_id, 0);
}

void MotorManager::stopAll() {
    if (running_) {
        running_ = false;

        if (receive_thread_.joinable()) {
            receive_thread_.join();
        }
    }

    // 所有电机发送 0 电流
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [id, state] : states_) {
        (void)state;
        sendCurrent(id, 0);
    }
}

bool MotorManager::sendCurrent(uint8_t motor_id, int16_t current) {
    if (motor_id < 1 || motor_id > 7) {
        return false;
    }

    // 限制电流范围
    current = std::clamp<int16_t>(current, -MAX_CURRENT, MAX_CURRENT);

    // 构建报文
    uint32_t control_id = getControlId(motor_id);
    CanMessage msg(control_id, 8);

    // 计算数据位置: ID 1/5 -> 0, ID 2/6 -> 2, ID 3/7 -> 4, ID 4 -> 6
    size_t data_index = ((motor_id - 1) % 4) * 2;

    msg.data[data_index] = (current >> 8) & 0xFF;
    msg.data[data_index + 1] = current & 0xFF;

    return can_.send(control_id, msg.data.data(), 8);
}

bool MotorManager::sendCurrentBatch(const std::unordered_map<uint8_t, int16_t>& currents) {
    if (currents.empty()) {
        return true;
    }

    // 按控制 ID 分组发送
    // 0x1FE: ID 1-4, 0x2FE: ID 5-7
    CanMessage msg_low(0x1FE, 8), msg_high(0x2FE, 8);

    for (const auto& [id, current_val] : currents) {
        size_t data_index = ((id - 1) % 4) * 2;
        int16_t clamped = std::clamp<int16_t>(current_val, -MAX_CURRENT, MAX_CURRENT);

        if (id <= 4) {
            msg_low.data[data_index] = (clamped >> 8) & 0xFF;
            msg_low.data[data_index + 1] = clamped & 0xFF;
        } else {
            msg_high.data[data_index] = (clamped >> 8) & 0xFF;
            msg_high.data[data_index + 1] = clamped & 0xFF;
        }
    }

    bool result = true;
    if (std::any_of(currents.begin(), currents.end(),
                   [](const auto& p) { return p.first <= 4; })) {
        result &= can_.send(msg_low);
    }
    if (std::any_of(currents.begin(), currents.end(),
                   [](const auto& p) { return p.first > 4; })) {
        result &= can_.send(msg_high);
    }

    return result;
}

bool MotorManager::getState(uint8_t motor_id, MotorState& state) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = states_.find(motor_id);
    if (it != states_.end()) {
        state = it->second;
        return true;
    }
    return false;
}

std::unordered_map<uint8_t, MotorState> MotorManager::getAllStates() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return states_;
}

void MotorManager::setZeroOffset(uint8_t motor_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = states_.find(motor_id);
    if (it != states_.end()) {
        it->second.zero_offset = it->second.raw_angle;
        it->second.offset_angle = 0;
    }
}

bool MotorManager::isRunning() const {
    return running_;
}

void MotorManager::setReceiveCallback(std::function<void(uint8_t, const MotorState&)> callback) {
    receive_callback_ = std::move(callback);
}

void MotorManager::enablePositionControl(bool enabled, double kp, double ki, double kd) {
    std::lock_guard<std::mutex> lock(mutex_);
    position_control_enabled_ = enabled;

    if (enabled) {
        for (auto& [id, pid] : pid_controllers_) {
            pid.setGains(kp, ki, kd);
        }
    }
}

void MotorManager::setTargetPosition(uint8_t motor_id, int32_t target_angle) {
    std::lock_guard<std::mutex> lock(control_mutex_);
    target_positions_[motor_id] = target_angle;

    // 如果还没有 PID 控制器，创建它
    if (pid_controllers_.find(motor_id) == pid_controllers_.end()) {
        pid_controllers_[motor_id] = PIDController(5.0, 0.0, 10.0, MAX_CURRENT, 5000);
    }
}

void MotorManager::receiveLoop() {
    CanMessage msg;

    while (running_) {
        if (!can_.receive(msg, 100)) {
            continue;
        }

        MotorState state;
        if (!parseMessage(msg, state)) {
            continue;
        }

        std::lock_guard<std::mutex> lock(mutex_);

        auto it = states_.find(state.id);
        if (it == states_.end()) {
            states_[state.id] = state;
            it = states_.find(state.id);
        }

        // 更新多圈角度
        int32_t diff = static_cast<int32_t>(state.raw_angle) -
                      static_cast<int32_t>(it->second.raw_angle);

        // 处理角度回绕
        if (diff > ANGLE_RANGE / 2) {
            diff -= ANGLE_RANGE;
        } else if (diff < -static_cast<int32_t>(ANGLE_RANGE / 2)) {
            diff += ANGLE_RANGE;
        }

        it->second.total_angle += diff;
        it->second.raw_angle = state.raw_angle;
        it->second.speed_rpm = state.speed_rpm;
        it->second.current = state.current;
        it->second.temperature = state.temperature;
        // 计算偏移角度
        it->second.offset_angle = static_cast<int32_t>(state.raw_angle) - it->second.zero_offset;

        // 位置闭环控制
        if (position_control_enabled_) {
            std::lock_guard<std::mutex> control_lock(control_mutex_);
            auto target_it = target_positions_.find(state.id);
            if (target_it != target_positions_.end()) {
                auto pid_it = pid_controllers_.find(state.id);
                if (pid_it != pid_controllers_.end()) {
                    int16_t output = static_cast<int16_t>(
                        pid_it->second.update(target_it->second, it->second.total_angle));
                    sendCurrent(state.id, output);
                }
            }
        }

        // 调用回调
        if (receive_callback_) {
            receive_callback_(state.id, it->second);
        }
    }
}

bool MotorManager::parseMessage(const CanMessage& msg, MotorState& state) {
    if (msg.data.size() < 7) {
        return false;
    }

    // 计算电机 ID
    uint8_t motor_id;
    if (0x205 <= msg.id && msg.id <= 0x208) {
        motor_id = msg.id - 0x204;  // 1-4
    } else if (0x209 <= msg.id && msg.id <= 0x20B) {
        motor_id = msg.id - 0x204;  // 5-7 (0x209 - 0x204 = 5)
    } else {
        return false;
    }

    state.id = motor_id;
    state.raw_angle = (msg.data[0] << 8) | msg.data[1];
    state.speed_rpm = static_cast<int16_t>((msg.data[2] << 8) | msg.data[3]);
    state.current = static_cast<int16_t>((msg.data[4] << 8) | msg.data[5]);
    state.temperature = msg.data[6];

    return true;
}

uint32_t MotorManager::getControlId(uint8_t motor_id) const {
    if (motor_id >= 1 && motor_id <= 4) {
        return 0x1FE;
    }
    return 0x2FE;
}

} // namespace gm6020
