/**
 * @file control_node_main.cpp
 * @brief ControlNode 独立进程入口
 *
 * 运行方式: ./control_node --motor-id 2
 *
 * 功能：订阅鼠标事件 Topic，计算目标位置，发布电机控制命令
 *
 * @date 2024
 */

#include <iostream>
#include <csignal>
#include <thread>
#include <chrono>
#include <atomic>
#include <getopt.h>

#include "dds/control_node.hpp"

std::atomic<bool> g_running(false);

void signalHandler(int signum) {
    std::cout << "\n收到信号 " << signum << "，正在关闭..." << std::endl;
    g_running = false;
}

void printUsage(const char* program_name) {
    std::cout << "用法: " << program_name << " [选项]\n"
              << "  -i, --motor-id <ID> 电机 ID (默认: 2)\n"
              << "  -h, --help         帮助\n"
              << std::endl;
}

int main(int argc, char* argv[]) {
    uint8_t motor_id = 2;

    static struct option long_options[] = {
        {"motor-id", required_argument, nullptr, 'i'},
        {"help", no_argument, nullptr, 'h'},
        {nullptr, 0, nullptr, 0}
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "i:h", long_options, nullptr)) != -1) {
        switch (opt) {
            case 'i': motor_id = static_cast<uint8_t>(std::stoi(optarg)); break;
            case 'h': printUsage(argv[0]); return 0;
            default: printUsage(argv[0]); return 1;
        }
    }

    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    std::cout << "========================================" << std::endl;
    std::cout << "  ControlNode - DDS 控制节点" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "电机 ID: " << static_cast<int>(motor_id) << std::endl;
    std::cout << "订阅: gm6020/mouse_events" << std::endl;
    std::cout << "发布: gm6020/motor_cmds" << std::endl;
    std::cout << "========================================" << std::endl;

    gm6020::dds::ControlNodeConfig config;
    config.motor_id = motor_id;
    config.position_kp = 5.0f;
    config.position_ki = 0.0f;
    config.position_kd = 10.0f;
    config.current_limit = 3000;
    config.angle_limit_min = -18000;
    config.angle_limit_max = 18000;
    config.mouse_topic_name = "gm6020/mouse_events";
    config.cmd_topic_name = "gm6020/motor_cmds";

    gm6020::dds::ControlNode control_node(config);

    // 设置鼠标事件回调
    control_node.setMouseEventCallback([](const gm6020::dds::MouseEventDDS& event) {
        if (event.type() == gm6020::dds::MOUSE_EVENT_WHEEL) {
            std::cout << "[Control] 收到滚轮: " << event.wheel() << std::endl;
        }
    });

    // 设置命令发布回调
    control_node.setCommandCallback([](const gm6020::dds::MotorControlCmd& cmd) {
        std::cout << "[Control] 发布命令: 位置=" << cmd.target_position() << std::endl;
    });

    control_node.start();

    std::cout << "ControlNode 运行中... (按 Ctrl+C 退出)" << std::endl;
    std::cout << "当前目标位置: " << control_node.getTargetPosition() << std::endl;

    g_running = true;
    while (g_running) {
        std::cout << "\r目标位置: " << control_node.getTargetPosition() / 100.0 << "°    " << std::flush;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    std::cout << std::endl;

    control_node.stop();
    std::cout << "ControlNode 已停止" << std::endl;

    return 0;
}
