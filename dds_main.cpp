/**
 * @file dds_main.cpp
 * @brief GM6020 DDS 主程序
 *
 * DDS 架构整合：
 * - InputNode: 读取鼠标事件
 * - ControlNode: 决策与 PID 控制
 * - ExecutionNode: CAN 通信与电机控制
 *
 * 使用方法:
 *   sudo ./gm6020_dds_node [OPTIONS]
 *
 * 选项:
 *   --motor=MOTOR_ID       电机ID (默认: 2)
 *   --device=DEV_PATH      鼠标设备路径 (默认: 自动检测)
 *   --can=CAN_DEV         CAN 设备 (默认: can0)
 *   --mock                 使用 Mock CAN (测试用)
 *   --help                 显示帮助信息
 *
 * @date 2024
 * @author GM6020 Project
 */

#include <iostream>
#include <string>
#include <cstring>
#include <csignal>
#include <thread>
#include <chrono>
#include <memory>
#include <getopt.h>

#include "dds/input_node.hpp"
#include "dds/control_node.hpp"
#include "dds/execution_node.hpp"
#include "gm6020.hpp"

// 全局退出标志
volatile sig_atomic_t g_exit_flag = 0;

//=============================================================================
// 信号处理
//=============================================================================

void signalHandler(int signum) {
    std::cout << "\nReceived signal " << signum << ", shutting down..." << std::endl;
    g_exit_flag = 1;

    // 设置 DDS 节点退出标志
    gm6020::dds::InputNode::setExitFlag(true);
}

//=============================================================================
// 帮助信息
//=============================================================================

void printHelp(const char* program_name) {
    std::cout << "Usage: " << program_name << " [OPTIONS]" << std::endl;
    std::cout << std::endl;
    std::cout << "GM6020 DDS Control Node" << std::endl;
    std::cout << std::endl;
    std::cout << "Options:" << std::endl;
    std::cout << "  --motor=MOTOR_ID       Motor ID (1-7, default: 2)" << std::endl;
    std::cout << "  --device=DEV_PATH     Mouse device path (default: auto)" << std::endl;
    std::cout << "  --can=CAN_DEV         CAN device (default: can0)" << std::endl;
    std::cout << "  --mock                 Use mock CAN for testing" << std::endl;
    std::cout << "  --help                 Show this help message" << std::endl;
    std::cout << std::endl;
    std::cout << "Examples:" << std::endl;
    std::cout << "  " << program_name << "                      # Run with defaults" << std::endl;
    std::cout << "  " << program_name << " --motor=3            # Control motor 3" << std::endl;
    std::cout << "  " << program_name << " --mock               # Test with mock CAN" << std::endl;
}

//=============================================================================
// 命令行参数解析
//=============================================================================

struct Options {
    uint8_t motor_id;
    std::string device_path;
    std::string can_device;
    bool use_mock;

    Options()
        : motor_id(2)
        , device_path("")
        , can_device("can0")
        , use_mock(false)
    {}
};

Options parseArgs(int argc, char* argv[]) {
    Options opts;

    static struct option long_options[] = {
        {"motor",   required_argument, nullptr, 0},
        {"device",  required_argument, nullptr, 0},
        {"can",     required_argument, nullptr, 0},
        {"mock",    no_argument,       nullptr, 0},
        {"help",    no_argument,       nullptr, 0},
        {nullptr,   0,                 nullptr, 0}
    };

    int option_index = 0;
    int c;

    while ((c = getopt_long(argc, argv, "", long_options, &option_index)) != -1) {
        switch (c) {
        case 0:
            if (strcmp(long_options[option_index].name, "motor") == 0) {
                opts.motor_id = static_cast<uint8_t>(std::stoi(optarg));
                if (opts.motor_id < 1 || opts.motor_id > 7) {
                    std::cerr << "Error: Motor ID must be between 1 and 7" << std::endl;
                    exit(1);
                }
            } else if (strcmp(long_options[option_index].name, "device") == 0) {
                opts.device_path = optarg;
            } else if (strcmp(long_options[option_index].name, "can") == 0) {
                opts.can_device = optarg;
            } else if (strcmp(long_options[option_index].name, "mock") == 0) {
                opts.use_mock = true;
            } else if (strcmp(long_options[option_index].name, "help") == 0) {
                printHelp(argv[0]);
                exit(0);
            }
            break;

        default:
            printHelp(argv[0]);
            exit(1);
        }
    }

    return opts;
}

//=============================================================================
// 主程序
//=============================================================================

int main(int argc, char* argv[]) {
    std::cout << "================================================" << std::endl;
    std::cout << "  GM6020 DDS Control Node" << std::endl;
    std::cout << "================================================" << std::endl;

    // 解析命令行参数
    Options options = parseArgs(argc, argv);

    std::cout << std::endl;
    std::cout << "Configuration:" << std::endl;
    std::cout << "  Motor ID:    " << static_cast<int>(options.motor_id) << std::endl;
    std::cout << "  Mouse:       " << (options.device_path.empty() ? "auto" : options.device_path) << std::endl;
    std::cout << "  CAN:         " << options.can_device << std::endl;
    std::cout << "  Mock mode:   " << (options.use_mock ? "yes" : "no") << std::endl;
    std::cout << std::endl;

    // 注册信号处理
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

    // 检查权限
    if (!options.use_mock) {
        std::cout << "Note: SocketCAN requires root privileges" << std::endl;
        std::cout << "If you encounter CAN errors, try running with sudo" << std::endl;
        std::cout << std::endl;
    }

    // 创建节点配置
    gm6020::dds::InputNodeConfig input_config;
    input_config.device_path = options.device_path;
    input_config.auto_reconnect = true;

    gm6020::dds::ControlNodeConfig control_config;
    control_config.motor_id = options.motor_id;
    control_config.position_mode_enabled = true;

    gm6020::dds::ExecutionNodeConfig execution_config;
    execution_config.motor_id = options.motor_id;
    execution_config.can_device = options.can_device;
    execution_config.use_mock_can = options.use_mock;

    // 创建节点
    std::cout << "Initializing DDS nodes..." << std::endl;

    std::unique_ptr<gm6020::dds::InputNode> input_node;
    std::unique_ptr<gm6020::dds::ControlNode> control_node;
    std::unique_ptr<gm6020::dds::ExecutionNode> execution_node;

    try {
        // 1. 创建 ExecutionNode (需要先启动，因为它初始化 CAN)
        std::cout << "[Main] Creating ExecutionNode..." << std::endl;
        execution_node = std::make_unique<gm6020::dds::ExecutionNode>(execution_config);
        if (!execution_node->start()) {
            std::cerr << "[Main] Failed to start ExecutionNode" << std::endl;
            return 1;
        }
        std::cout << "[Main] ExecutionNode started" << std::endl;

        // 2. 创建 ControlNode
        std::cout << "[Main] Creating ControlNode..." << std::endl;
        control_node = std::make_unique<gm6020::dds::ControlNode>(control_config);
        control_node->start();
        std::cout << "[Main] ControlNode started" << std::endl;

        // 3. 创建 InputNode
        std::cout << "[Main] Creating InputNode..." << std::endl;
        input_node = std::make_unique<gm6020::dds::InputNode>(input_config);
        if (!input_node->start()) {
            std::cerr << "[Main] Failed to start InputNode" << std::endl;
            return 1;
        }
        std::cout << "[Main] InputNode started" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "[Main] Exception during initialization: " << e.what() << std::endl;
        return 1;
    }

    std::cout << std::endl;
    std::cout << "================================================" << std::endl;
    std::cout << "  All nodes started successfully!" << std::endl;
    std::cout << "================================================" << std::endl;
    std::cout << std::endl;
    std::cout << "Controls:" << std::endl;
    std::cout << "  - Move mouse to control motor position" << std::endl;
    std::cout << "  - Left mouse button: Enable/Disable motor" << std::endl;
    std::cout << "  - Mouse wheel: Fine adjustment" << std::endl;
    std::cout << "  - Press Ctrl+C to exit" << std::endl;
    std::cout << std::endl;

    // 主循环
    uint64_t last_status_time = 0;
    while (!g_exit_flag) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        // 定期显示状态
        uint64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();

        if (now - last_status_time > 1000) {
            gm6020::MotorState state;
            if (execution_node->getMotorState(state)) {
                std::cout << "\r[Motor " << static_cast<int>(state.motor_id) << "] "
                          << "Angle: " << state.total_angle
                          << " | RPM: " << state.speed_rpm
                          << " | Current: " << state.current
                          << " | Temp: " << static_cast<int>(state.temperature) << "°C  "
                          << std::flush;
            }
            last_status_time = now;
        }
    }

    std::cout << std::endl << std::endl;

    // 停止节点
    std::cout << "Stopping nodes..." << std::endl;

    if (input_node) {
        input_node->stop();
        std::cout << "  InputNode: " << input_node->getEventCount() << " events processed" << std::endl;
    }

    if (control_node) {
        control_node->stop();
    }

    if (execution_node) {
        execution_node->stop();
    }

    std::cout << std::endl;
    std::cout << "Shutdown complete." << std::endl;

    return 0;
}
