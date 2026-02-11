/**
 * @file can_types.hpp
 * @brief CAN 总线数据类型定义
 * @author GM6020 C++ Port
 * @date 2026-02-10
 */

#ifndef CAN_TYPES_HPP
#define CAN_TYPES_HPP

#include <cstdint>
#include <string>
#include <vector>
#include <chrono>

namespace gm6020 {

/**
 * @brief CAN 配置参数
 */
struct CanConfig {
    std::string channel;      // CAN 通道名称，如 "can0"
    uint32_t bitrate;         // 波特率，如 1000000 (1Mbps)
    bool loopback{false};     // 环回模式（用于测试）

    // 默认配置
    CanConfig() : channel("can0"), bitrate(1000000), loopback(false) {}
    CanConfig(std::string ch, uint32_t br, bool lb = false)
        : channel(std::move(ch)), bitrate(br), loopback(lb) {}
};

/**
 * @brief CAN 报文结构
 */
struct CanMessage {
    uint32_t id{0};                        // CAN 标识符
    std::vector<uint8_t> data{};           // 数据域 (0-8 字节)
    bool is_extended{false};              // 扩展帧标识
    uint64_t timestamp{0};                // 时间戳 (微秒)

    // 便捷构造函数
    explicit CanMessage(uint32_t can_id = 0, size_t data_len = 0)
        : id(can_id), data(data_len, 0), is_extended(false), timestamp(0) {}

    // 检查数据长度是否有效
    bool isValid() const {
        return data.size() <= 8;
    }

    // 获取数据长度
    size_t getDataLength() const {
        return data.size();
    }
};

/**
 * @brief 电机状态数据
 */
struct MotorState {
    uint8_t id{0};              // 电机 ID (1-7)
    uint16_t raw_angle{0};      // 原始角度 (0-8191)
    int16_t speed_rpm{0};       // 速度 (RPM)
    int16_t current{0};         // 电流值
    uint8_t temperature{0};     // 温度

    // 扩展数据
    int32_t total_angle{0};     // 多圈累计角度
    int32_t offset_angle{0};    // 零点偏移后的角度
    int32_t zero_offset{0};     // 零点偏移量

    MotorState() = default;
    explicit MotorState(uint8_t motor_id) : id(motor_id) {}

    // 检查是否已初始化
    bool isInitialized() const {
        return id != 0;
    }
};

/**
 * @brief 电机控制命令
 */
struct MotorCommand {
    uint8_t motor_id{0};        // 电机 ID
    int16_t current_value{0};   // 电流值 (-16384 ~ 16384)
    bool valid{false};          // 命令是否有效

    MotorCommand() = default;
    MotorCommand(uint8_t id, int16_t cur) : motor_id(id), current_value(cur), valid(true) {}

    static MotorCommand make(uint8_t id, int16_t cur) {
        return MotorCommand(id, cur);
    }
};

} // namespace gm6020

#endif // CAN_TYPES_HPP
