/**
 * @file mouse_event.hpp
 * @brief DDS 鼠标事件数据类型
 *
 * 使用 CycloneDDS-CXX IDL 生成的类型
 *
 * @date 2024
 */

#ifndef DDS_MOUSE_EVENT_HPP_
#define DDS_MOUSE_EVENT_HPP_

// 使用 IDL 生成的类型
#include "dds/idl/gm6020_types.hpp"

namespace gm6020 {
namespace dds {

// 便捷类型别名
using MouseEventType = uint8_t;
using MouseButton = uint8_t;

// 常量保持兼容
constexpr uint8_t MOUSE_EVENT_MOTION_VAL = 0;
constexpr uint8_t MOUSE_EVENT_WHEEL_VAL = 1;
constexpr uint8_t MOUSE_EVENT_BUTTON_PRESS_VAL = 2;
constexpr uint8_t MOUSE_EVENT_BUTTON_RELEASE_VAL = 3;

constexpr uint8_t MOUSE_BUTTON_LEFT_VAL = 1;
constexpr uint8_t MOUSE_BUTTON_RIGHT_VAL = 2;
constexpr uint8_t MOUSE_BUTTON_MIDDLE_VAL = 4;

}  // namespace dds
}  // namespace gm6020

#endif  // DDS_MOUSE_EVENT_HPP_
