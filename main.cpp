/**
 * @file main.cpp
 * @brief GM6020 电机控制主程序
 * @details 交互式控制工具，支持电流模式和位置闭环
 * @author GM6020 C++ Port
 * @date 2026-02-10
 */

#include <iostream>
#include <string>
#include <limits>
#include <csignal>
#include <memory>
#include <thread>
#include <chrono>

#include "ican_interface.hpp"
#include "motor/motor_manager.hpp"

using namespace gm6020;

// 全局变量用于优雅退出
volatile sig_atomic_t running = 1;

void signalHandler(int) {
    running = 0;
}

void printBanner() {
    std::cout << "\n";
    std::cout << "==================================================\n";
    std::cout << "   RoboMaster GM6020 交互式控制工具 (C++版)\n";
    std::cout << "   输入 'q' 随时退出\n";
    std::cout << "==================================================\n";
}

void printMenu() {
    std::cout << "\n--- 指令菜单 ---\n";
    std::cout << "  [1] 选择电机 ID\n";
    std::cout << "  [2] 电流模式\n";
    std::cout << "  [3] 位置闭环 (软件 PID)\n";
    std::cout << "  [4] 显示电机状态\n";
    std::cout << "  [q] 退出\n";
}

bool getValidInput(const std::string& prompt, int min_val, int max_val, int& value) {
    std::cout << prompt;
    std::string input;
    std::cin >> input;

    if (input == "q" || input == "Q") {
        return false;
    }

    try {
        value = std::stoi(input);
        if (value < min_val || value > max_val) {
            std::cout << "⚠️ 输入超出范围，请输入 " << min_val << " 到 " << max_val << "\n";
            return false;
        }
        return true;
    } catch (...) {
        std::cout << "⚠️ 输入格式错误，请输入数字\n";
        return false;
    }
}

bool getLongInput(const std::string& prompt, long& value) {
    std::cout << prompt;
    std::string input;
    std::cin >> input;

    if (input == "q" || input == "Q") {
        return false;
    }

    try {
        value = std::stol(input);
        return true;
    } catch (...) {
        std::cout << "⚠️ 输入格式错误，请输入数字\n";
        return false;
    }
}

int main() {
    // 设置信号处理
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    printBanner();

    // 初始化 CAN
    CanConfig config;
    config.channel = "can0";
    config.bitrate = 1000000;

    std::cout << "\nCAN 配置:\n";
    std::cout << "  通道: " << config.channel << "\n";
    std::cout << "  波特率: " << config.bitrate << "\n";

    auto can = CanFactory::createSocketCan();
    if (!can->init(config)) {
        std::cerr << "❌ CAN 初始化失败: " << can->getLastError() << "\n";
        std::cerr << "请检查:\n";
        std::cerr << "  1. USB-CAN 模块是否连接\n";
        std::cerr << "  2. 是否执行: sudo ip link set " << config.channel << " up\n";
        return 1;
    }

    std::cout << "✅ CAN 接口 " << config.channel << " 初始化成功\n";

    // 创建电机管理器
    MotorManager motor_manager(*can);

    // 启动电机 1（默认）
    std::cout << "\n启动电机状态接收...\n";
    motor_manager.start(1);
    motor_manager.setZeroOffset(1);

    int current_motor_id = 1;
    int mode = 0;

    while (running) {
        printMenu();
        std::cout << "\n选择操作: ";
        std::string choice;
        std::cin >> choice;

        if (choice == "q" || choice == "Q") {
            break;
        }

        int op = std::stoi(choice);

        switch (op) {
            case 1: {  // 选择电机
                int motor_id;
                if (getValidInput("请输入电机 ID (1-7): ", 1, 7, motor_id)) {
                    motor_manager.start(motor_id);
                    current_motor_id = motor_id;
                    std::cout << "已选择电机 " << motor_id << "\n";
                }
                break;
            }

            case 2: {  // 电流模式
                long current;
                if (!getLongInput("请输入电流值 (-16384 到 16384): ", current)) {
                    break;
                }

                std::cout << "发送电流指令: " << current << "\n";
                std::cout << "按 Ctrl+C 停止，或输入新值继续...\n";

                while (running) {
                    motor_manager.sendCurrent(current_motor_id, static_cast<int16_t>(current));
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                }
                break;
            }

            case 3: {  // 位置闭环
                long target;
                if (!getLongInput("请输入目标位置 (多圈累计角度): ", target)) {
                    break;
                }

                std::cout << "启用位置闭环控制...\n";
                std::cout << "  目标位置: " << target << "\n";
                std::cout << "  PID 参数: Kp=5.0, Ki=0.0, Kd=10.0\n";
                std::cout << "按 Ctrl+C 停止\n";

                motor_manager.enablePositionControl(true);
                motor_manager.setTargetPosition(current_motor_id, static_cast<int32_t>(target));

                while (running) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                }

                motor_manager.enablePositionControl(false);
                motor_manager.sendCurrent(current_motor_id, 0);
                std::cout << "已停止位置闭环\n";
                break;
            }

            case 4: {  // 显示状态
                MotorState state;
                if (motor_manager.getState(current_motor_id, state)) {
                    std::cout << "\n电机 " << static_cast<int>(state.id) << " 状态:\n";
                    std::cout << "  原始角度: " << state.raw_angle << " (0-8191)\n";
                    std::cout << "  累计角度: " << state.total_angle << "\n";
                    std::cout << "  速度: " << state.speed_rpm << " RPM\n";
                    std::cout << "  电流: " << state.current << "\n";
                    std::cout << "  温度: " << static_cast<int>(state.temperature) << "°C\n";
                } else {
                    std::cout << "未收到电机 " << current_motor_id << " 的反馈\n";
                }
                break;
            }

            default:
                std::cout << "无效选项\n";
        }
    }

    // 清理
    std::cout << "\n正在停止...\n";
    motor_manager.stopAll();
    can->shutdown();
    std::cout << "程序已退出\n";

    return 0;
}
