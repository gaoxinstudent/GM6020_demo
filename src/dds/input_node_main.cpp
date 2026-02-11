/**
 * @file input_node_main.cpp
 * @brief InputNode 独立进程入口
 *
 * 运行方式: ./input_node --mouse /dev/input/event9
 *
 * 功能：读取 evdev 鼠标设备，发布鼠标事件到 DDS Topic
 *
 * @date 2024
 */

#include <iostream>
#include <csignal>
#include <thread>
#include <chrono>
#include <atomic>
#include <getopt.h>

#include "dds/input_node.hpp"

std::atomic<bool> g_running(false);

void signalHandler(int signum) {
    std::cout << "\n收到信号 " << signum << "，正在关闭..." << std::endl;
    g_running = false;
}

void printUsage(const char* program_name) {
    std::cout << "用法: " << program_name << " [选项]\n"
              << "  -m, --mouse <设备> 鼠标设备 (默认: /dev/input/event9)\n"
              << "  -h, --help         帮助\n"
              << std::endl;
}

int main(int argc, char* argv[]) {
    std::string mouse_device = "/dev/input/event9";

    static struct option long_options[] = {
        {"mouse", required_argument, nullptr, 'm'},
        {"help", no_argument, nullptr, 'h'},
        {nullptr, 0, nullptr, 0}
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "m:h", long_options, nullptr)) != -1) {
        switch (opt) {
            case 'm': mouse_device = optarg; break;
            case 'h': printUsage(argv[0]); return 0;
            default: printUsage(argv[0]); return 1;
        }
    }

    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    std::cout << "========================================" << std::endl;
    std::cout << "  InputNode - DDS 鼠标输入节点" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "鼠标设备: " << mouse_device << std::endl;
    std::cout << "Topic: gm6020/mouse_events" << std::endl;
    std::cout << "========================================" << std::endl;

    gm6020::dds::InputNodeConfig config;
    config.device_path = mouse_device;
    config.auto_reconnect = true;
    config.topic_name = "gm6020/mouse_events";

    gm6020::dds::InputNode input_node(config);

    // 设置回调显示收到的鼠标事件
    input_node.setLocalCallback([](const gm6020::dds::MouseEventDDS& event) {
        const char* type_name;
        switch (event.type()) {
            case gm6020::dds::MOUSE_EVENT_WHEEL: type_name = "WHEEL"; break;
            case gm6020::dds::MOUSE_EVENT_MOTION: type_name = "MOTION"; break;
            case gm6020::dds::MOUSE_EVENT_BUTTON_PRESS: type_name = "BTN_PRESS"; break;
            case gm6020::dds::MOUSE_EVENT_BUTTON_RELEASE: type_name = "BTN_RELEASE"; break;
            default: type_name = "UNKNOWN"; break;
        }
        std::cout << "[Input] " << type_name
                  << " wheel=" << event.wheel() << std::endl;
    });

    if (!input_node.start()) {
        std::cerr << "错误: InputNode 启动失败" << std::endl;
        return 1;
    }

    std::cout << "InputNode 运行中... (滚动鼠标滚轮测试，按 Ctrl+C 退出)" << std::endl;

    g_running = true;
    while (g_running) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    input_node.stop();
    std::cout << "InputNode 已停止" << std::endl;

    return 0;
}
