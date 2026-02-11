/**
 * @file input_node.cpp
 * @brief InputNode 实现
 *
 * @date 2024
 */

#include "dds/input_node.hpp"
#include <sys/time.h>
#include <cerrno>

namespace gm6020 {
namespace dds {

std::atomic<bool> InputNode::exit_flag_(false);

InputNode::InputNode(const InputNodeConfig& config)
    : DDSNode(DDSConfig("InputNode", 0))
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

    // 尝试打开设备
    if (!tryOpenDevice()) {
        running_ = false;
        return false;
    }

    // 创建 DDS Topic 发布者
    try {
        mouse_publisher_ = std::make_unique<Publisher<MouseEventDDS>>(
            *this, config_.topic_name, qos::bestEffortWriter());
    } catch (const ::dds::core::Exception& e) {
        std::cerr << "InputNode DDS 错误: " << e.what() << std::endl;
        running_ = false;
        return false;
    }

    read_thread_ = std::thread(&InputNode::readLoop, this);
    return true;
}

void InputNode::stop() {
    // 先设置退出标志，让线程尽快退出
    exit_flag_ = true;

    if (!running_.exchange(false)) return;
    if (read_thread_.joinable()) {
        read_thread_.join();
    }
    if (mouse_input_) {
        mouse_input_->close();
        mouse_input_.reset();
    }
    mouse_publisher_.reset();

    // 重置退出标志
    exit_flag_ = false;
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

uint64_t InputNode::getTimestamp() {
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    return static_cast<uint64_t>(tv.tv_sec) * 1000000ULL + tv.tv_usec;
}

void InputNode::setLocalCallback(std::function<void(const MouseEventDDS&)> callback) {
    local_callback_ = callback;
}

void InputNode::onMouseEvent(const MouseEvent& event) {
    MouseEventDDS dds_event;
    dds_event.timestamp(getTimestamp());

    // 转换事件类型 (使用 uint8_t)
    dds_event.type(static_cast<uint8_t>(event.type));

    // 转换坐标和按钮
    dds_event.dx(event.dx);
    dds_event.dy(event.dy);
    dds_event.wheel(event.wheel);
    dds_event.button(static_cast<uint8_t>(event.button));

    event_count_++;

    // 发布到 DDS
    if (mouse_publisher_) {
        mouse_publisher_->publish(dds_event);
    }

    // 调用本地回调
    if (local_callback_) {
        local_callback_(dds_event);
    }
}

void InputNode::readLoop() {
    while (running_ && !exit_flag_) {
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

        MouseEvent event;
        // 使用 pollEvent 替代 readEvent，避免阻塞
        if (mouse_input_->pollEvent(event)) {
            onMouseEvent(event);
        }
        // 没有事件时短暂休眠，避免 busy loop
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

}  // namespace dds
}  // namespace gm6020
