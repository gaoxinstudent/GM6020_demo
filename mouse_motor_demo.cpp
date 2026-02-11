/**
 * @file mouse_motor_demo.cpp
 * @brief 鼠标控制电机演示程序
 * @author GM6020 C++ Port
 * @date 2026-02-10
 *
 * 功能：
 * 1. 鼠标移动映射到电机位置环控制
 * 2. 滚轮调整目标角度
 * 3. 左右键切换旋转方向
 * 4. 角度限制在 ±180 度
 */

#include "input/mouse_motor_control.hpp"
#include "can/ican_interface.hpp"
#include <csignal>
#include <iostream>
#include <memory>

// 全局控制对象
std::unique_ptr<gm6020::MouseMotorControl> g_control;
std::atomic<bool> g_running(true);

// 信号处理
void signalHandler(int) {
    g_running = false;
    if (g_control) {
        g_control->stop();
    }
}

// 打印帮助信息
void printHelp() {
    std::cout << "========================================" << std::endl;
    std::cout << "     鼠标控制电机 - 演示程序" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
    std::cout << "操作说明:" << std::endl;
    std::cout << "  移动鼠标     : 控制电机旋转位置" << std::endl;
    std::cout << "  滚轮向上     : 增加目标角度 +15°" << std::endl;
    std::cout << "  滚轮向下     : 减少目标角度 -15°" << std::endl;
    std::cout << "  左键/右键    : 切换旋转方向" << std::endl;
    std::cout << std::endl;
    std::cout << "实时状态:" << std::endl;
    std::cout << "  [方向切换]   : 当按下左键或右键时触发" << std::endl;
    std::cout << std::endl;
    std::cout << "按键 Ctrl+C 退出程序" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
}

int main(int argc, char** argv) {
    std::cout << "========================================" << std::endl;
    std::cout << "     鼠标控制电机 - 位置环演示程序" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;

    // 解析参数
    uint8_t motor_id = 2;
    bool use_mock = false;

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printHelp();
            return 0;
        } else if (arg == "--mock") {
            use_mock = true;
        } else if (arg.substr(0, 8) == "--motor=") {
            motor_id = static_cast<uint8_t>(std::stoi(arg.substr(8)));
            if (motor_id < 1 || motor_id > 7) {
                std::cerr << "错误: 电机ID必须在1-7之间" << std::endl;
                return 1;
            }
        }
    }

    // 注册信号处理
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    // 创建 CAN 接口
    std::unique_ptr<gm6020::ICanInterface> can;

    // 初始化 CAN
    if (use_mock) {
        std::cout << "[模式] 使用 Mock CAN（模拟模式）" << std::endl;
        can = gm6020::CanFactory::createMock();
        if (!can->init({"can0", 1000000})) {
            std::cerr << "错误: Mock CAN 初始化失败" << std::endl;
            return 1;
        }
    } else {
        std::cout << "[模式] 使用 SocketCAN" << std::endl;
        can = gm6020::CanFactory::createSocketCan();
        if (!can->init({"can0", 1000000})) {
            std::cerr << "错误: CAN 初始化失败 - " << can->getLastError() << std::endl;
            std::cerr << "请检查: sudo ip link set can0 up type can bitrate 1000000" << std::endl;
            return 1;
        }
        std::cout << "✅ CAN 接口已初始化" << std::endl;
    }

    // 配置参数
    gm6020::MouseMotorConfig config;
    config.min_angle = -180;      // ±180度限制
    config.max_angle = 180;
    config.angle_per_dx = 2.0;     // 鼠标X移动敏感度
    config.angle_per_dy = 2.0;    // 鼠标Y移动敏感度
    config.angle_per_wheel = 1.0; // 滚轮敏感度
    config.kp = 5.0;
    config.ki = 0.0;
    config.kd = 10.0;
    config.max_current = 3000;

    // 创建控制对象
    g_control = std::make_unique<gm6020::MouseMotorControl>(*can, motor_id);
    g_control->setConfig(config);

    // 初始化
    if (!g_control->init()) {
        std::cerr << "错误: 初始化失败" << std::endl;
        return 1;
    }

    // 运行控制循环
    g_control->run();

    return 0;
}
