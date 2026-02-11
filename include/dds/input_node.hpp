/**
 * @file input_node.hpp
 * @brief InputNode 头文件
 */

#ifndef INPUT_NODE_HPP_
#define INPUT_NODE_HPP_

#include "dds/dds_base.hpp"
#include "gm6020.hpp"
#include "input/mouse_input.hpp"
#include <memory>
#include <atomic>
#include <thread>
#include <chrono>
#include <iostream>
#include <csignal>

namespace gm6020 {
namespace dds {

struct InputNodeConfig {
    std::string device_path;
    bool auto_reconnect;
    uint32_t event_buffer_size;

    InputNodeConfig()
        : device_path("")
        , auto_reconnect(true)
        , event_buffer_size(64)
    {}
};

class InputNode : public DDSNode {
public:
    explicit InputNode(const InputNodeConfig& config);
    ~InputNode() override;

    InputNode(const InputNode&) = delete;
    InputNode& operator=(const InputNode&) = delete;

    bool start();
    void stop();
    bool isRunning() const { return running_; }
    uint64_t getEventCount() const { return event_count_; }
    static void setExitFlag(bool flag) { exit_flag_ = flag; }

private:
    InputNodeConfig config_;
    std::unique_ptr<MouseInput> mouse_input_;
    std::atomic<bool> running_;
    std::atomic<bool> connected_;
    std::atomic<uint64_t> event_count_;
    std::thread read_thread_;
    static std::atomic<bool> exit_flag_;

    void readLoop();
    bool tryOpenDevice();
    void publishMouseEvent(const MouseInput::Event& event);
    void handleButtonEvent(const MouseInput::Event& event, uint64_t timestamp);
    void handleMotionEvent(const MouseInput::Event& event, uint64_t timestamp);
    void handleWheelEvent(const MouseInput::Event& event, uint64_t timestamp);
    static uint64_t getTimestamp();
};

}  // namespace dds
}  // namespace gm6020

#endif  // INPUT_NODE_HPP_
