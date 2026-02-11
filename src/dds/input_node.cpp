/**
 * @file input_node.cpp
 * @brief InputNode 实现
 */

#include "dds/input_node.hpp"
#include <sys/time.h>
#include <cerrno>
#include <cstring>

namespace gm6020 {
namespace dds {

std::atomic<bool> InputNode::exit_flag_(false);

InputNode::InputNode(const InputNodeConfig& config)
    : DDSNode(DDSConfig{.node_name = "InputNode", .domain_id = 0})
    , config_(config)
    , running_(false)
    , connected_(false)
    , event_count_(0)
{}

InputNode::~InputNode() {
    stop();
}

bool InputNode::start() {
    if (running_.exchange(true)) return false;
    read_thread_ = std::thread(&InputNode::readLoop, this);
    return true;
}

void InputNode::stop() {
    if (!running_.exchange(false)) return;
    if (read_thread_.joinable()) {
        read_thread_.join();
    }
    if (mouse_input_) {
        mouse_input_->close();
        mouse_input_.reset();
    }
}

bool InputNode::tryOpenDevice() {
    if (mouse_input_) {
        mouse_input_->close();
        mouse_input_.reset();
    }

    mouse_input_ = std::make_unique<MouseInput>();

    if (!config_.device_path.empty()) {
        if (mouse_input_->open(config_.device_path)) {
            connected_ = true;
            return true;
        }
    } else {
        if (mouse_input_->openAuto()) {
            connected_ = true;
            return true;
        }
    }

    connected_ = false;
    return false;
}

void InputNode::readLoop() {
    while (!exit_flag_) {
        if (!connected_ || !mouse_input_) {
            if (config_.auto_reconnect) {
                if (!tryOpenDevice()) {
                    std::this_thread::sleep_for(std::chrono::seconds(1));
                    continue;
                }
            } else {
                break;
            }
        }

        MouseInput::Event event;
        int32_t result = mouse_input_->readEvent(event);

        if (result == 0) {
            publishMouseEvent(event);
        } else if (result == -EAGAIN) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        } else {
            connected_ = false;
            if (!config_.auto_reconnect) break;
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }
}

void InputNode::publishMouseEvent(const MouseInput::Event& event) {
    uint64_t timestamp = getTimestamp();

    switch (event.type) {
    case MouseInput::EventType::BUTTON_PRESS:
    case MouseInput::EventType::BUTTON_RELEASE:
        handleButtonEvent(event, timestamp);
        break;
    case MouseInput::EventType::MOTION:
        handleMotionEvent(event, timestamp);
        break;
    case MouseInput::EventType::WHEEL:
        handleWheelEvent(event, timestamp);
        break;
    default:
        break;
    }
}

void InputNode::handleButtonEvent(const MouseInput::Event& event, uint64_t timestamp) {
    MouseButton button = MouseButton::LEFT;
    if (event.code == BTN_RIGHT) button = MouseButton::RIGHT;
    else if (event.code == BTN_MIDDLE) button = MouseButton::MIDDLE;

    MouseEvent msg;
    msg.type = (event.type == MouseInput::EventType::BUTTON_PRESS)
                ? MouseEventType::BUTTON_PRESS
                : MouseEventType::BUTTON_RELEASE;
    msg.button = button;
    msg.dx = 0;
    msg.dy = 0;
    msg.wheel = 0;
    msg.timestamp = timestamp;
    msg.is_pressed = (event.type == MouseInput::EventType::BUTTON_PRESS);

    event_count_++;
}

void InputNode::handleMotionEvent(const MouseInput::Event& event, uint64_t timestamp) {
    MouseEvent msg;
    msg.type = MouseEventType::MOTION;
    msg.button = MouseButton::LEFT;
    msg.dx = event.value;
    msg.dy = 0;
    msg.wheel = 0;
    msg.timestamp = timestamp;
    msg.is_pressed = false;
    event_count_++;
}

void InputNode::handleWheelEvent(const MouseInput::Event& event, uint64_t timestamp) {
    MouseEvent msg;
    msg.type = MouseEventType::WHEEL;
    msg.button = MouseButton::LEFT;
    msg.dx = 0;
    msg.dy = 0;
    msg.wheel = event.value;
    msg.timestamp = timestamp;
    msg.is_pressed = false;
    event_count_++;
}

uint64_t InputNode::getTimestamp() {
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    return static_cast<uint64_t>(tv.tv_sec) * 1000000ULL + tv.tv_usec;
}

}  // namespace dds
}  // namespace gm6020
