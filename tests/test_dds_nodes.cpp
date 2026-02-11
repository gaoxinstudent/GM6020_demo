/**
 * @file test_dds_nodes.cpp
 * @brief DDS 节点单元测试
 *
 * 测试内容：
 * - Mock DDS 通信
 * - InputNode → ControlNode 消息传递
 * - ControlNode → ExecutionNode 消息传递
 * - PID 控制器测试
 *
 * @date 2024
 * @author GM6020 Project
 */

#include <gtest/gtest.h>
#include <memory>
#include <thread>
#include <chrono>
#include <atomic>

#include "dds/mock_dds_adapter.hpp"
#include "gm6020.hpp"
#include "core/pid_controller.hpp"

//=============================================================================
// Mock DDS 测试
//=============================================================================

/**
 * @brief 测试基本消息传递
 */
TEST(MockDDSTest, BasicPublishSubscribe) {
    using namespace gm6020::dds::mock;

    // 创建发布者和订阅者
    auto publisher = std::make_shared<MockPublisher<gm6020::MouseEvent>>("test_publisher");
    int received_count = 0;
    gm6020::MouseEvent last_event;

    auto subscriber = std::make_shared<MockSubscriber<gm6020::MouseEvent>>(
        "test_subscriber",
        [&received_count, &last_event](const gm6020::MouseEvent& event) {
            received_count++;
            last_event = event;
        });

    // 连接
    subscriber->connect(*publisher);
    subscriber->start();

    // 发布消息
    gm6020::MouseEvent event;
    event.type = gm6020::MouseEventType::MOTION;
    event.dx = 100;
    event.dy = 50;
    event.timestamp = 123456789;

    publisher->publish(event);

    // 等待消息传递
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    // 验证
    EXPECT_EQ(1, received_count);
    EXPECT_EQ(gm6020::MouseEventType::MOTION, last_event.type);
    EXPECT_EQ(100, last_event.dx);
    EXPECT_EQ(50, last_event.dy);

    subscriber->stop();
}

/**
 * @ 测试批量消息传递
 */
TEST(MockDDSTest, BatchMessages) {
    using namespace gm6020::dds::mock;

    auto publisher = std::make_shared<MockPublisher<int>>("batch_publisher");
    std::vector<int> received_values;

    auto subscriber = std::make_shared<MockSubscriber<int>>(
        "batch_subscriber",
        [&received_values](int value) {
            received_values.push_back(value);
        });

    subscriber->connect(*publisher);
    subscriber->start();

    // 批量发布
    for (int i = 0; i < 10; i++) {
        publisher->publish(i);
    }

    // 等待传递
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    // 验证
    EXPECT_EQ(10, received_values.size());
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(i, received_values[i]);
    }

    subscriber->stop();
}

/**
 * @brief 测试线程安全队列
 */
TEST(ThreadSafeQueueTest, BasicOperations) {
    using namespace gm6020::dds::mock;

    ThreadSafeQueue<int> queue;

    // 初始为空
    EXPECT_TRUE(queue.empty());
    EXPECT_EQ(0, queue.size());

    // 推送元素
    queue.push(42);
    EXPECT_FALSE(queue.empty());
    EXPECT_EQ(1, queue.size());

    // 弹出元素
    int value;
    EXPECT_TRUE(queue.try_pop(value));
    EXPECT_EQ(42, value);
    EXPECT_TRUE(queue.empty());
}

/**
 * @brief 测试多生产者多消费者
 */
TEST(ThreadSafeQueueTest, MultiThreaded) {
    using namespace gm6020::dds::mock;

    ThreadSafeQueue<int> queue;
    std::atomic<int> producer_count{0};
    std::atomic<int> consumer_count{0};

    // 生产者线程
    auto producer = std::thread([&queue, &producer_count]() {
        for (int i = 0; i < 100; i++) {
            queue.push(i);
            producer_count++;
        }
    });

    // 消费者线程
    auto consumer = std::thread([&queue, &consumer_count]() {
        int received = 0;
        int value;
        while (queue.try_pop(value)) {
            received++;
        }
        consumer_count.store(received);
    });

    producer.join();
    consumer.join();

    // 验证
    EXPECT_EQ(100, producer_count.load());
    EXPECT_EQ(100, consumer_count.load());
    EXPECT_TRUE(queue.empty());
}

//=============================================================================
// GM6020 类型测试
//=============================================================================

/**
 * @brief 测试 MouseEvent 构造
 */
TEST(GM6020TypesTest, MouseEventConstruction) {
    gm6020::MouseEvent event;

    EXPECT_EQ(gm6020::MouseEventType::MOTION, event.type);
    EXPECT_EQ(0, event.dx);
    EXPECT_EQ(0, event.dy);
    EXPECT_EQ(0, event.wheel);
    EXPECT_FALSE(event.is_pressed);

    // 参数化构造
    gm6020::MouseEvent event2(
        gm6020::MouseEventType::BUTTON_PRESS,
        10, 20, 5,
        gm6020::MouseButton::LEFT,
        12345,
        true
    );

    EXPECT_EQ(gm6020::MouseEventType::BUTTON_PRESS, event2.type);
    EXPECT_EQ(10, event2.dx);
    EXPECT_EQ(20, event2.dy);
    EXPECT_EQ(5, event2.wheel);
    EXPECT_EQ(gm6020::MouseButton::LEFT, event2.button);
    EXPECT_EQ(12345, event2.timestamp);
    EXPECT_TRUE(event2.is_pressed);
}

/**
 * @brief 测试 MotorControlCmd 构造
 */
TEST(GM6020TypesTest, MotorControlCmdConstruction) {
    gm6020::MotorControlCmd cmd;

    EXPECT_EQ(0, cmd.motor_id);
    EXPECT_EQ(gm6020::ControlMode::CURRENT_MODE, cmd.mode);
    EXPECT_EQ(0, cmd.target_value);
    EXPECT_FALSE(cmd.enable);

    // 参数化构造
    gm6020::MotorControlCmd cmd2(
        3,
        gm6020::ControlMode::POSITION_MODE,
        5000,
        true,
        true,
        18000
    );

    EXPECT_EQ(3, cmd2.motor_id);
    EXPECT_EQ(gm6020::ControlMode::POSITION_MODE, cmd2.mode);
    EXPECT_EQ(5000, cmd2.target_value);
    EXPECT_TRUE(cmd2.enable);
    EXPECT_TRUE(cmd2.position_mode);
    EXPECT_EQ(18000, cmd2.target_position);
}

/**
 * @brief 测试 MotorState 构造
 */
TEST(GM6020TypesTest, MotorStateConstruction) {
    gm6020::MotorState state;

    EXPECT_EQ(0, state.motor_id);
    EXPECT_EQ(0, state.total_angle);
    EXPECT_EQ(0, state.speed_rpm);
    EXPECT_EQ(0, state.current);
    EXPECT_EQ(0, state.temperature);

    // 参数化构造
    gm6020::MotorState state2(
        2,
        8192,
        1000,
        2500,
        45,
        987654321
    );

    EXPECT_EQ(2, state2.motor_id);
    EXPECT_EQ(8192, state2.total_angle);
    EXPECT_EQ(1000, state2.speed_rpm);
    EXPECT_EQ(2500, state2.current);
    EXPECT_EQ(45, state2.temperature);
    EXPECT_EQ(987654321, state2.timestamp);
}

//=============================================================================
// PID 控制器测试
//=============================================================================

/**
 * @brief 测试 PID 基本功能
 */
TEST(PIDControllerTest, BasicOperation) {
    gm6020::PIDController pid;

    pid.setGains(1.0f, 0.0f, 0.0f);  // 纯 P 控制
    pid.setLimits(-1000, 1000);
    pid.reset();

    // 第一次更新
    float output1 = pid.update(100.0f, 0.0f);  // 目标100，当前0
    EXPECT_FLOAT_EQ(100.0f, output1);

    // 接近目标
    float output2 = pid.update(100.0f, 90.0f);  // 目标100，当前90
    EXPECT_FLOAT_EQ(10.0f, output2);

    // 达到目标
    float output3 = pid.update(100.0f, 100.0f);
    EXPECT_FLOAT_EQ(0.0f, output3);
}

/**
 * @brief 测试 PID 输出限制
 */
TEST(PIDControllerTest, OutputLimits) {
    gm6020::PIDController pid;

    pid.setGains(10.0f, 0.0f, 0.0f);
    pid.setLimits(-100, 100);  // 限制在 ±100
    pid.reset();

    // 大偏差应该被限制
    float output = pid.update(100.0f, 0.0f);  // 偏差100，期望输出1000
    EXPECT_FLOAT_EQ(100.0f, output);  // 但被限制在100
}

/**
 * @brief 测试 PID 重置
 */
TEST(PIDControllerTest, Reset) {
    gm6020::PIDController pid;

    pid.setGains(1.0f, 0.1f, 0.0f);
    pid.reset();

    // 先运行几次
    pid.update(100.0f, 0.0f);
    pid.update(100.0f, 50.0f);

    // 重置
    pid.reset();

    // 积分项应该被清零
    EXPECT_FLOAT_EQ(0.0f, pid.getIntegral());
}

//=============================================================================
// Integration Tests
//=============================================================================

/**
 * @brief 测试模拟数据流：Input → Control → Execution
 */
TEST(IntegrationTest, DataFlowSimulation) {
    using namespace gm6020::dds::mock;

    // 创建 Mock 发布者和订阅者
    auto mouse_pub = std::make_shared<MockPublisher<gm6020::MouseEvent>>("mouse_events");
    auto cmd_pub = std::make_shared<MockPublisher<gm6020::MotorControlCmd>>("motor_cmds");

    std::vector<gm6020::MotorControlCmd> received_cmds;

    // 模拟 ControlNode 行为
    auto control_sim = std::make_shared<MockSubscriber<gm6020::MouseEvent>>(
        "control_sim",
        [&mouse_pub, &cmd_pub, &received_cmds](const gm6020::MouseEvent& event) {
            // 模拟 ControlNode 的鼠标到电机的映射逻辑
            if (event.type == gm6020::MouseEventType::MOTION) {
                gm6020::MotorControlCmd cmd;
                cmd.motor_id = 2;
                cmd.mode = gm6020::ControlMode::POSITION_MODE;
                cmd.target_value = event.dx * 50;  // 简单的映射
                cmd.enable = true;
                cmd.position_mode = true;
                cmd.target_position = event.dx * 50;

                cmd_pub->publish(cmd);
            }
        });

    // 模拟 ExecutionNode 行为
    auto exec_sim = std::make_shared<MockSubscriber<gm6020::MotorControlCmd>>(
        "exec_sim",
        [&received_cmds](const gm6020::MotorControlCmd& cmd) {
            received_cmds.push_back(cmd);
        });

    // 连接
    control_sim->connect(*mouse_pub);
    exec_sim->connect(*cmd_pub);
    control_sim->start();
    exec_sim->start();

    // 发送鼠标事件
    gm6020::MouseEvent event;
    event.type = gm6020::MouseEventType::MOTION;
    event.dx = 100;  // 鼠标移动100像素
    event.timestamp = 12345;

    mouse_pub->publish(event);

    // 等待处理
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    // 验证
    EXPECT_EQ(1, received_cmds.size());
    EXPECT_EQ(2, received_cmds[0].motor_id);
    EXPECT_EQ(5000, received_cmds[0].target_value);  // 100 * 50

    control_sim->stop();
    exec_sim->stop();
}

//=============================================================================
// Main
//=============================================================================

int main(int argc, char** argv) {
    std::cout << "========================================" << std::endl;
    std::cout << "  GM6020 DDS Node Tests" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;

    ::testing::InitGoogleTest(&argc, argv);

    int result = RUN_ALL_TESTS();

    std::cout << std::endl;
    if (result == 0) {
        std::cout << "All tests passed!" << std::endl;
    } else {
        std::cout << "Some tests failed." << std::endl;
    }

    return result;
}
