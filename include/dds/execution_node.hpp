/**
 * @file execution_node.hpp
 * @brief ExecutionNode 头文件
 *
 * DDS 执行节点：订阅控制命令，发送 CAN 指令，发布电机状态
 *
 * @date 2024
 */

#ifndef DDS_EXECUTION_NODE_HPP_
#define DDS_EXECUTION_NODE_HPP_

#include "dds/dds_base.hpp"
#include "dds/dds_types.hpp"
#include "can/ican_interface.hpp"
#include "can/can_types.hpp"
#include "motor/motor_manager.hpp"
#include <memory>
#include <atomic>
#include <thread>
#include <functional>

namespace gm6020 {
namespace dds {

/**
 * @brief ExecutionNode 配置
 */
struct ExecutionNodeConfig {
    std::string can_interface;
    uint8_t motor_id;
    float position_kp;
    float position_ki;
    float position_kd;
    int32_t current_limit;
    bool use_mock_can;

    ExecutionNodeConfig()
        : can_interface("can0")
        , motor_id(2)
        , position_kp(80.0f)
        , position_ki(0.0f)
        , position_kd(5.0f)
        , current_limit(8000)
        , use_mock_can(true)
    {}
};

/**
 * @brief 执行节点
 *
 * 职责：
 * - 订阅 MotorControlCmd Topic
 * - 通过 MotorManager 发送 CAN 命令
 * - 发布电机状态到 MotorState Topic
 */
class ExecutionNode : public DDSNode {
public:
    explicit ExecutionNode(const ExecutionNodeConfig& config);
    ~ExecutionNode() override;

    ExecutionNode(const ExecutionNode&) = delete;
    ExecutionNode& operator=(const ExecutionNode&) = delete;

    bool start();
    void stop();
    bool isRunning() const { return running_; }

    MotorState getMotorState() const;
    void sendCurrent(int16_t current);
    void setZeroOffset();

    // 设置命令回调（用于调试）
    void setCommandCallback(std::function<void(const MotorControlCmd&)> callback) {
        cmd_callback_ = callback;
    }

private:
    void executionLoop();
    void onMotorStateUpdate(uint8_t motor_id, const MotorState& state);
    void onMotorCommand(const MotorControlCmd& cmd);

    ExecutionNodeConfig config_;
    std::unique_ptr<ICanInterface> can_interface_;
    std::unique_ptr<MotorManager> motor_manager_;
    std::atomic<bool> running_;
    std::thread execution_thread_;

    // DDS 订阅者
    std::unique_ptr<Subscriber<MotorControlCmd>> cmd_subscriber_;

    // 本地回调
    std::function<void(const MotorControlCmd&)> cmd_callback_;

    std::atomic<int32_t> last_command_target_;
    std::atomic<int16_t> last_command_current_;
    MotorState current_state_;
    mutable std::mutex state_mutex_;
};

}  // namespace dds
}  // namespace gm6020

#endif  // DDS_EXECUTION_NODE_HPP_
