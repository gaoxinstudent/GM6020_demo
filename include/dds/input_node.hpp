/**
 * @file input_node.hpp
 * @brief InputNode 头文件
 *
 * DDS 输入节点：读取 evdev 鼠标设备并发布鼠标事件到 DDS Topic
 *
 * @date 2024
 */

#ifndef DDS_INPUT_NODE_HPP_
#define DDS_INPUT_NODE_HPP_

#include "dds/dds_base.hpp"
#include "dds/dds_types.hpp"
#include "input/mouse_input.hpp"
#include <memory>
#include <atomic>
#include <thread>
#include <functional>
#include <csignal>

namespace gm6020 {
namespace dds {

/**
 * @brief InputNode 配置
 */
struct InputNodeConfig {
    std::string device_path;
    bool auto_reconnect;
    std::string topic_name;

    InputNodeConfig()
        : device_path("/dev/input/event9")
        , auto_reconnect(true)
        , topic_name("gm6020/mouse_events")
    {}
};

/**
 * @brief DDS 输入节点
 *
 * 职责：
 * - 打开并读取 evdev 鼠标设备
 * - 将原始鼠标事件转换为 DDS 消息
 * - 发布到 mouse_events Topic
 */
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

    // 设置鼠标事件回调（用于本地调试）
    void setLocalCallback(std::function<void(const MouseEventDDS&)> callback);

private:
    void readLoop();
    bool tryOpenDevice();
    void onMouseEvent(const MouseEvent& event);
    static uint64_t getTimestamp();

    InputNodeConfig config_;
    std::unique_ptr<MouseInput> mouse_input_;
    std::atomic<bool> running_;
    std::atomic<bool> connected_;
    std::atomic<uint64_t> event_count_;
    std::thread read_thread_;
    static std::atomic<bool> exit_flag_;

    // DDS 发布者（使用指针，因为 Publisher 需要 NonCopyable）
    std::unique_ptr<Publisher<MouseEventDDS>> mouse_publisher_;

    // 本地回调（可选，用于调试）
    std::function<void(const MouseEventDDS&)> local_callback_;
};

}  // namespace dds
}  // namespace gm6020

#endif  // DDS_INPUT_NODE_HPP_
