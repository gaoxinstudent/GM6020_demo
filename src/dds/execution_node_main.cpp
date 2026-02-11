/**
 * @file execution_node_main.cpp
 * @brief ExecutionNode 独立进程入口
 *
 * 运行方式: ./execution_node --can can0 --motor-id 2 --real
 *
 * 功能：订阅控制命令 Topic，发送 CAN 指令控制电机
 *
 * @date 2024
 */

#include <iostream>
#include <csignal>
#include <thread>
#include <chrono>
#include <atomic>
#include <getopt.h>

#include "can/ican_interface.hpp"
#include "can/can_types.hpp"
#include "motor/motor_manager.hpp"
#include "dds/execution_node.hpp"

std::atomic<bool> g_running(false);

void signalHandler(int signum) {
    std::cout << "\n收到信号 " << signum << "，正在关闭..." << std::endl;
    g_running = false;
}

void printUsage(const char* program_name) {
    std::cout << "用法: " << program_name << " [选项]\n"
              << "  -c, --can <接口>   CAN 接口 (默认: can0)\n"
              << "  -i, --motor-id <ID> 电机 ID (默认: 2)\n"
              << "  -r, --real         使用真实 CAN\n"
              << "  -h, --help         帮助\n"
              << std::endl;
}

int main(int argc, char* argv[]) {
    std::string can_interface = "can0";
    uint8_t motor_id = 2;
    bool use_real_can = false;

    static struct option long_options[] = {
        {"can", required_argument, nullptr, 'c'},
        {"motor-id", required_argument, nullptr, 'i'},
        {"real", no_argument, nullptr, 'r'},
        {"help", no_argument, nullptr, 'h'},
        {nullptr, 0, nullptr, 0}
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "c:i:rh", long_options, nullptr)) != -1) {
        switch (opt) {
            case 'c': can_interface = optarg; break;
            case 'i': motor_id = static_cast<uint8_t>(std::stoi(optarg)); break;
            case 'r': use_real_can = true; break;
            case 'h': printUsage(argv[0]); return 0;
            default: printUsage(argv[0]); return 1;
        }
    }

    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    std::cout << "========================================" << std::endl;
    std::cout << "  ExecutionNode - DDS 执行节点" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "CAN: " << can_interface << (use_real_can ? " (真实)" : " (Mock)") << std::endl;
    std::cout << "电机 ID: " << static_cast<int>(motor_id) << std::endl;
    std::cout << "订阅: gm6020/motor_cmds" << std::endl;
    std::cout << "========================================" << std::endl;

    gm6020::dds::ExecutionNodeConfig config;
    config.can_interface = can_interface;
    config.motor_id = motor_id;
    config.position_kp = 5.0f;
    config.position_ki = 0.0f;
    config.position_kd = 10.0f;
    config.use_mock_can = !use_real_can;

    gm6020::dds::ExecutionNode exec_node(config);

    // 设置命令回调
    exec_node.setCommandCallback([](const gm6020::dds::MotorControlCmd& cmd) {
        std::cout << "[Execution] 收到命令: 位置=" << cmd.target_position()
                  << " kp=" << cmd.kp() << " ki=" << cmd.ki() << " kd=" << cmd.kd() << std::endl;
    });

    if (!exec_node.start()) {
        std::cerr << "错误: ExecutionNode 启动失败" << std::endl;
        return 1;
    }

    std::cout << "ExecutionNode 运行中... (按 Ctrl+C 退出)" << std::endl;

    g_running = true;
    int64_t last_print = 0;
    while (g_running) {
        auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();

        if (now - last_print >= 500) {
            gm6020::MotorState state = exec_node.getMotorState();
            std::cout << "\r"
                      << "位置: " << state.total_angle / 100.0 << "° | "
                      << "速度: " << state.speed_rpm << "RPM | "
                      << "电流: " << state.current << " | "
                      << "温度: " << state.temperature << "°C    " << std::flush;
            last_print = now;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    std::cout << std::endl;

    exec_node.stop();
    std::cout << "ExecutionNode 已停止" << std::endl;

    return 0;
}
