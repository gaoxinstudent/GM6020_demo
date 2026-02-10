/**
 * @file mouse_demo.cpp
 * @brief 鼠标输入演示程序
 * @author GM6020 C++ Port
 * @date 2026-02-10
 */

#include "input/mouse_input.hpp"
#include <iostream>
#include <csignal>
#include <atomic>

// 全局标志位，用于优雅退出
std::atomic<bool> running(true);

// 信号处理
void signalHandler(int) {
    running = false;
}

// 获取按钮名称
std::string getButtonName(gm6020::MouseButton btn) {
    switch (btn) {
        case gm6020::MouseButton::LEFT:   return "LEFT";
        case gm6020::MouseButton::RIGHT:  return "RIGHT";
        case gm6020::MouseButton::MIDDLE: return "MIDDLE";
        case gm6020::MouseButton::SIDE:   return "SIDE";
        case gm6020::MouseButton::EXTRA:  return "EXTRA";
        default:                          return "UNKNOWN";
    }
}

int main(int argc, char** argv) {
    std::cout << "========================================" << std::endl;
    std::cout << "       鼠标输入演示程序" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "按 Ctrl+C 退出" << std::endl;
    std::cout << std::endl;

    // 注册信号处理
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    // 创建鼠标输入实例
    gm6020::MouseInput mouse;

    if (argc > 1) {
        // 指定设备
        std::string device = argv[1];
        std::cout << "正在打开设备: " << device << std::endl;
        if (!mouse.open(device)) {
            std::cerr << "错误: 无法打开设备 - " << mouse.getLastError() << std::endl;
            return 1;
        }
    } else {
        // 自动检测
        std::cout << "正在自动检测鼠标设备..." << std::endl;
        if (!mouse.open()) {
            std::cerr << "错误: " << mouse.getLastError() << std::endl;
            std::cerr << "提示: 确保你有权限访问该设备，或尝试加入 input 组" << std::endl;
            std::cerr << "      sudo usermod -aG input $USER" << std::endl;
            return 1;
        }
    }

    std::cout << "设备已连接！" << std::endl;
    std::cout << std::endl;

    // 统计信息
    struct {
        int64_t total_dx = 0;
        int64_t total_dy = 0;
        int64_t click_count = 0;
        int64_t wheel_count = 0;
    } stats;

    // 设置回调（用于按键事件）
    mouse.setCallback([&stats](const gm6020::MouseEvent& ev) {
        if (ev.type == gm6020::MouseEventType::BUTTON_PRESS) {
            stats.click_count++;
            std::cout << "[CLICK] " << getButtonName(ev.button)
                      << " (总计: " << stats.click_count << ")" << std::endl;
        } else if (ev.type == gm6020::MouseEventType::BUTTON_RELEASE) {
            std::cout << "[RELEASE] " << getButtonName(ev.button) << std::endl;
        } else if (ev.type == gm6020::MouseEventType::WHEEL) {
            stats.wheel_count++;
            std::cout << "[WHEEL] " << ev.wheel
                      << " (总计: " << stats.wheel_count << ")" << std::endl;
        }
    });

    // 主循环
    std::cout << "开始读取鼠标输入..." << std::endl;
    std::cout << "----------------------------------------" << std::endl;

    while (running) {
        gm6020::MouseEvent event;
        if (mouse.pollEvent(event)) {
            if (event.type == gm6020::MouseEventType::MOTION) {
                stats.total_dx += event.dx;
                stats.total_dy += event.dy;
                std::cout << "[MOTION] dx=" << event.dx
                          << " dy=" << event.dy
                          << " | 累计: dx=" << stats.total_dx
                          << " dy=" << stats.total_dy << std::endl;
            }
        }
    }

    std::cout << "----------------------------------------" << std::endl;
    std::cout << "统计信息:" << std::endl;
    std::cout << "  总移动 X: " << stats.total_dx << std::endl;
    std::cout << "  总移动 Y: " << stats.total_dy << std::endl;
    std::cout << "  点击次数: " << stats.click_count << std::endl;
    std::cout << "  滚轮次数: " << stats.wheel_count << std::endl;

    mouse.close();
    std::cout << std::endl << "程序已退出。" << std::endl;

    return 0;
}
