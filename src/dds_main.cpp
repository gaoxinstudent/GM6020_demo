/**
 * @file dds_main.cpp
 * @brief GM6020 DDS 节点测试程序
 *
 * 支持三种运行模式：
 *   - input:   InputNode (读取鼠标 → DDS Topic)
 *   - control: ControlNode (DDS Topic → 决策 → DDS Topic)
 *   - execution: ExecutionNode (DDS Topic → CAN 发送)
 *
 * @date 2024
 */

#include <iostream>
#include <csignal>
#include <chrono>
#include <thread>
#include <atomic>
#include <getopt.h>
#include <string>

#include "input/mouse_input.hpp"
#include "can/ican_interface.hpp"
#include "can/can_types.hpp"
#include "motor/motor_manager.hpp"
#include "dds/input_node.hpp"
#include "dds/control_node.hpp"
#include "dds/execution_node.hpp"

std::atomic<bool> g_running(false);

void signalHandler(int signum) {
    std::cout << "\n收到信号 " << signum << "，正在关闭..." << std::endl;
    g_running = false;
}

void printUsage(const char* program_name) {
    std::cout << "用法: " << program_name << " [选项]\n"
              << "  模式选项:\n"
              << "    --role input      运行 InputNode (读取鼠标 → DDS)\n"
              << "    --role control    运行 ControlNode (DDS → 决策 → DDS)\n"
              << "    --role execution  运行 ExecutionNode (DDS → CAN)\n"
              << "    --role all        运行完整架构 (单进程内所有节点)\n"
              << "  通用选项:\n"
              << "    -c, --can <接口>   CAN 接口 (默认: can0)\n"
              << "    -m, --mouse <设备> 鼠标设备 (默认: /dev/input/event9)\n"
              << "    -i, --motor-id <ID> 电机 ID (默认: 2)\n"
              << "    -r, --real         使用真实 CAN\n"
              << "    -h, --help         帮助\n"
              << std::endl;
}

// ==================== InputNode 模式 ====================
void runInputNode(const std::string& mouse_device) {
    std::cout << "========================================" << std::endl;
    std::cout << "  InputNode 模式 - 读取鼠标发布到 DDS" << std::endl;
    std::cout << "========================================" << std::endl;

    gm6020::dds::InputNodeConfig config;
    config.device_path = mouse_device;
    config.auto_reconnect = true;
    config.topic_name = "gm6020/mouse_events";

    gm6020::dds::InputNode input_node(config);

    // 设置本地回调用于调试显示
    input_node.setLocalCallback([](const gm6020::dds::MouseEventDDS& event) {
        std::cout << "[DDS发布] type=" << static_cast<int>(event.type())
                  << " dx=" << event.dx() << " dy=" << event.dy()
                  << " wheel=" << event.wheel() << std::endl;
    });

    input_node.start();

    std::cout << "InputNode 运行中... (Ctrl+C 退出)" << std::endl;
    std::cout << "Topic: " << config.topic_name << std::endl;

    g_running = true;
    while (g_running) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    input_node.stop();
    std::cout << "InputNode 已停止" << std::endl;
}

// ==================== ControlNode 模式 ====================
void runControlNode() {
    std::cout << "========================================" << std::endl;
    std::cout << "  ControlNode 模式 - 订阅鼠标发布控制命令" << std::endl;
    std::cout << "========================================" << std::endl;

    gm6020::dds::ControlNodeConfig config;
    config.motor_id = 2;
    config.position_kp = 5.0f;
    config.position_ki = 0.0f;
    config.position_kd = 10.0f;
    config.current_limit = 3000;
    config.angle_limit_min = -18000;
    config.angle_limit_max = 18000;
    config.mouse_topic_name = "gm6020/mouse_events";
    config.cmd_topic_name = "gm6020/motor_cmds";

    gm6020::dds::ControlNode control_node(config);

    // 设置回调用于调试显示
    // control_node.setMouseEventCallback([](const gm6020::dds::MouseEventDDS& event) {
    //     std::cout << "[鼠标事件] type=" << static_cast<int>(event.type())
    //               << " wheel=" << event.wheel() << std::endl;
    // });

    control_node.setCommandCallback([](const gm6020::dds::MotorControlCmd& cmd) {
        std::cout << "[DDS发布] 电机=" << static_cast<int>(cmd.motor_id())
                  << " 目标位置=" << cmd.target_position() << std::endl;
    });

    control_node.start();

    std::cout << "ControlNode 运行中... (Ctrl+C 退出)" << std::endl;
    std::cout << "订阅: " << config.mouse_topic_name << std::endl;
    std::cout << "发布: " << config.cmd_topic_name << std::endl;
    std::cout << "当前目标位置: " << control_node.getTargetPosition() << std::endl;

    g_running = true;
    while (g_running) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    control_node.stop();
    std::cout << "ControlNode 已停止" << std::endl;
}

// ==================== ExecutionNode 模式 ====================
void runExecutionNode(const std::string& can_interface, bool use_real_can, uint8_t motor_id) {
    std::cout << "========================================" << std::endl;
    std::cout << "  ExecutionNode 模式 - 订阅命令发送 CAN" << std::endl;
    std::cout << "========================================" << std::endl;

    // 创建 CAN 接口
    std::unique_ptr<gm6020::ICanInterface> can;
    if (use_real_can) {
        std::cout << "使用真实 CAN: " << can_interface << std::endl;
        can = gm6020::CanFactory::createSocketCan();
        gm6020::CanConfig config;
        config.channel = can_interface;
        config.bitrate = 1000000;
        if (!can->init(config)) {
            std::cerr << "错误: CAN 初始化失败" << std::endl;
            return;
        }
    } else {
        std::cout << "使用 Mock CAN (无真实电机)" << std::endl;
        can = gm6020::CanFactory::createMock();
        gm6020::CanConfig config;
        config.channel = can_interface;
        config.bitrate = 1000000;
        config.loopback = true;
        can->init(config);
    }

    gm6020::dds::ExecutionNodeConfig config;
    config.can_interface = can_interface;
    config.motor_id = motor_id;
    config.position_kp = 5.0f;
    config.position_ki = 0.0f;
    config.position_kd = 10.0f;
    config.use_mock_can = !use_real_can;

    gm6020::dds::ExecutionNode exec_node(config);

    exec_node.start();

    std::cout << "ExecutionNode 运行中... (Ctrl+C 退出)" << std::endl;
    std::cout << "电机 ID: " << static_cast<int>(motor_id) << std::endl;

    g_running = true;
    int64_t last_print = 0;
    while (g_running) {
        auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();

        // 定期打印状态
        if (now - last_print >= 1000) {
            gm6020::MotorState state = exec_node.getMotorState();
            std::cout << "[电机状态] 位置=" << state.total_angle / 100.0
                      << "° 速度=" << state.speed_rpm << "RPM"
                      << " 电流=" << state.current << " 温度=" << state.temperature << "°C" << std::endl;
            last_print = now;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    exec_node.stop();
    std::cout << "ExecutionNode 已停止" << std::endl;
}

// ==================== All-in-One 模式 ====================
void runAllInOne(const std::string& can_interface, bool use_real_can,
                 const std::string& mouse_device, uint8_t motor_id) {
    std::cout << "========================================" << std::endl;
    std::cout << "  All-in-One 模式 - 单进程完整架构" << std::endl;
    std::cout << "========================================" << std::endl;

    // 创建 CAN 接口
    std::unique_ptr<gm6020::ICanInterface> can;
    if (use_real_can) {
        std::cout << "使用真实 CAN: " << can_interface << std::endl;
        can = gm6020::CanFactory::createSocketCan();
        gm6020::CanConfig config;
        config.channel = can_interface;
        config.bitrate = 1000000;
        if (!can->init(config)) {
            std::cerr << "错误: CAN 初始化失败" << std::endl;
            return;
        }
    } else {
        std::cout << "使用 Mock CAN (无真实电机，模拟测试)" << std::endl;
        can = gm6020::CanFactory::createMock();
        gm6020::CanConfig config;
        config.channel = can_interface;
        config.bitrate = 1000000;
        config.loopback = true;
        can->init(config);
    }

    // 创建所有节点
    gm6020::dds::InputNodeConfig input_config;
    input_config.device_path = mouse_device;
    input_config.auto_reconnect = true;
    input_config.topic_name = "gm6020/mouse_events";

    gm6020::dds::ControlNodeConfig control_config;
    control_config.motor_id = motor_id;
    control_config.position_kp = 5.0f;
    control_config.position_ki = 0.0f;
    control_config.position_kd = 10.0f;
    control_config.current_limit = 3000;
    control_config.angle_limit_min = -18000;
    control_config.angle_limit_max = 18000;
    control_config.mouse_topic_name = "gm6020/mouse_events";
    control_config.cmd_topic_name = "gm6020/motor_cmds";

    gm6020::dds::ExecutionNodeConfig exec_config;
    exec_config.can_interface = can_interface;
    exec_config.motor_id = motor_id;
    exec_config.position_kp = 5.0f;
    exec_config.position_ki = 0.0f;
    exec_config.position_kd = 10.0f;
    exec_config.use_mock_can = !use_real_can;

    auto input_node = std::make_unique<gm6020::dds::InputNode>(input_config);
    auto control_node = std::make_unique<gm6020::dds::ControlNode>(control_config);
    auto exec_node = std::make_unique<gm6020::dds::ExecutionNode>(exec_config);

    // 设置本地回调用于显示数据流
    input_node->setLocalCallback([](const gm6020::dds::MouseEventDDS& event) {
        const char* type_name;
        switch (event.type()) {
            case gm6020::dds::MOUSE_EVENT_WHEEL: type_name = "WHEEL"; break;
            case gm6020::dds::MOUSE_EVENT_MOTION: type_name = "MOTION"; break;
            case gm6020::dds::MOUSE_EVENT_BUTTON_PRESS: type_name = "BTN_PRESS"; break;
            case gm6020::dds::MOUSE_EVENT_BUTTON_RELEASE: type_name = "BTN_RELEASE"; break;
            default: type_name = "UNKNOWN"; break;
        }
        // std::cout << "[Input] type=" << type_name
        //           << " dx=" << event.dx()
        //           << " dy=" << event.dy()
        //           << " wheel=" << event.wheel()
        //           << " btn=" << static_cast<int>(event.button()) << std::endl;
    });

    control_node->setCommandCallback([](const gm6020::dds::MotorControlCmd& cmd) {
        std::cout << "[Control] 发布命令: 位置=" << cmd.target_position() << std::endl;
    });

    // 启动所有节点
    std::cout << "\n启动节点..." << std::endl;

    input_node->start();
    std::cout << "  ✓ InputNode 已启动" << std::endl;

    control_node->start();
    std::cout << "  ✓ ControlNode 已启动" << std::endl;

    exec_node->start();
    std::cout << "  ✓ ExecutionNode 已启动" << std::endl;

    std::cout << "\n运行中... (Ctrl+C 退出)" << std::endl;
    std::cout << "操作: 滚动鼠标滚轮控制电机位置" << std::endl;
    std::cout << std::endl;

    g_running = true;
    int64_t last_print = 0;
    while (g_running) {
        auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();

        // 定期打印状态
        if (now - last_print >= 500) {
            gm6020::MotorState state = exec_node->getMotorState();
            std::cout << "\r目标: " << control_node->getTargetPosition() / 100.0
                      << "° | 实际: " << state.total_angle / 100.0 << "° | "
                      << "电流: " << state.current << "     " << std::flush;
            last_print = now;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    std::cout << std::endl << "\n停止节点..." << std::endl;

    exec_node->stop();
    std::cout << "  ✓ ExecutionNode 已停止" << std::endl;

    control_node->stop();
    std::cout << "  ✓ ControlNode 已停止" << std::endl;

    input_node->stop();
    std::cout << "  ✓ InputNode 已停止" << std::endl;

    std::cout << "程序退出" << std::endl;
}

int main(int argc, char* argv[]) {
    std::string role = "all";
    std::string can_interface = "can0";
    std::string mouse_device = "/dev/input/event9";
    uint8_t motor_id = 2;
    bool use_real_can = false;

    static struct option long_options[] = {
        {"role", required_argument, nullptr, 'R'},
        {"can", required_argument, nullptr, 'c'},
        {"mouse", required_argument, nullptr, 'm'},
        {"motor-id", required_argument, nullptr, 'i'},
        {"real", no_argument, nullptr, 'r'},
        {"help", no_argument, nullptr, 'h'},
        {nullptr, 0, nullptr, 0}
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "R:c:m:i:rh", long_options, nullptr)) != -1) {
        switch (opt) {
            case 'R': role = optarg; break;
            case 'c': can_interface = optarg; break;
            case 'm': mouse_device = optarg; break;
            case 'i': motor_id = static_cast<uint8_t>(std::stoi(optarg)); break;
            case 'r': use_real_can = true; break;
            case 'h': printUsage(argv[0]); return 0;
            default: printUsage(argv[0]); return 1;
        }
    }

    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    std::cout << "========================================" << std::endl;
    std::cout << "  GM6020 DDS 节点测试" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "模式: " << role << std::endl;
    std::cout << "CAN: " << can_interface << (use_real_can ? " (真实)" : " (Mock)") << std::endl;
    std::cout << "鼠标: " << mouse_device << std::endl;
    std::cout << "电机ID: " << static_cast<int>(motor_id) << std::endl;
    std::cout << "========================================" << std::endl;

    if (role == "input") {
        runInputNode(mouse_device);
    } else if (role == "control") {
        runControlNode();
    } else if (role == "execution") {
        runExecutionNode(can_interface, use_real_can, motor_id);
    } else if (role == "all") {
        runAllInOne(can_interface, use_real_can, mouse_device, motor_id);
    } else {
        std::cerr << "错误: 未知模式 '" << role << "'" << std::endl;
        std::cerr << "可用模式: input, control, execution, all" << std::endl;
        return 1;
    }

    return 0;
}
