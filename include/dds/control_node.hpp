/**
 * @file control_node.hpp
 * @brief ControlNode 头文件
 *
 * DDS 控制节点：订阅鼠标事件，处理决策逻辑，发布电机控制命令
 *
 * @date 2024
 */

#ifndef DDS_CONTROL_NODE_HPP_
#define DDS_CONTROL_NODE_HPP_

#include "dds/dds_base.hpp"
#include "dds/dds_types.hpp"
#include "core/pid_controller.hpp"
#include <memory>
#include <atomic>
#include <mutex>
#include <functional>

namespace gm6020 {
namespace dds {

/**
 * @brief ControlNode 配置
 */
struct ControlNodeConfig {
    uint8_t motor_id;
    float position_kp;
    float position_ki;
    float position_kd;
    int32_t current_limit;
    int32_t angle_limit_min;
    int32_t angle_limit_max;
    std::string mouse_topic_name;
    std::string cmd_topic_name;

    ControlNodeConfig()
        : motor_id(2)
        , position_kp(5.0f)
        , position_ki(0.0f)
        , position_kd(10.0f)
        , current_limit(3000)
        , angle_limit_min(-18000)
        , angle_limit_max(18000)
        , mouse_topic_name("gm6020/mouse_events")
        , cmd_topic_name("gm6020/motor_cmds")
    {}
};

/**
 * @brief 控制节点
 *
 * 职责：
 * - 订阅鼠标事件 Topic
 * - 将鼠标输入转换为目标位置
 * - 发布电机控制命令到 Topic
 */
class ControlNode : public DDSNode {
public:
    explicit ControlNode(const ControlNodeConfig& config);
    ~ControlNode() override;

    ControlNode(const ControlNode&) = delete;
    ControlNode& operator=(const ControlNode&) = delete;

    void start();
    void stop();
    bool isRunning() const { return running_; }
    int32_t getTargetPosition() const { return target_position_; }

    // 设置鼠标事件回调（用于本地调试）
    void setMouseEventCallback(std::function<void(const MouseEventDDS&)> callback);

    // 设置控制命令回调（用于本地调试）
    void setCommandCallback(std::function<void(const MotorControlCmd&)> callback);

private:
    void onMouseEvent(const MouseEventDDS& event);
    void controlLoop();
    void updateTargetPosition(int32_t delta);
    int32_t clampAngle(int32_t angle) const;

    ControlNodeConfig config_;
    std::atomic<bool> running_;
    std::thread control_thread_;

    // 目标位置（0.01度单位）
    std::atomic<int32_t> target_position_;
    int32_t last_target_position_;
    std::mutex target_mutex_;

    // DDS 订阅者和发布者
    std::unique_ptr<Subscriber<MouseEventDDS>> mouse_subscriber_;
    std::unique_ptr<Publisher<MotorControlCmd>> cmd_publisher_;

    // 本地回调
    std::function<void(const MouseEventDDS&)> mouse_callback_;
    std::function<void(const MotorControlCmd&)> cmd_callback_;
};

}  // namespace dds
}  // namespace gm6020

#endif  // DDS_CONTROL_NODE_HPP_
