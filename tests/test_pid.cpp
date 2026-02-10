/**
 * @file test_pid.cpp
 * @brief PID 控制器单元测试
 * @author GM6020 C++ Port
 * @date 2026-02-10
 */

#include <gtest/gtest.h>
#include "core/pid_controller.hpp"

using namespace gm6020;

TEST(PIDController, BasicUpdate) {
    PIDController pid(1.0, 0.0, 0.0, 1000, 500);

    // 初始状态应该输出 0
    double output = pid.update(100.0, 0.0);
    EXPECT_NEAR(output, 100.0, 0.001);
}

TEST(PIDController, ProportionalGain) {
    PIDController pid(5.0, 0.0, 0.0, 1000, 500);

    // 误差为 100，Kp=5，期望输出 500
    double output = pid.update(100.0, 0.0);
    EXPECT_NEAR(output, 500.0, 0.001);
}

TEST(PIDController, IntegralGain) {
    PIDController pid(0.0, 0.1, 0.0, 1000, 500);

    // 多次更新使积分累积
    pid.update(100.0, 0.0);  // 积分 = 100
    pid.update(100.0, 0.0);  // 积分 = 200
    pid.update(100.0, 0.0);  // 积分 = 300

    double output = pid.update(100.0, 0.0);  // 积分 = 400
    EXPECT_NEAR(output, 40.0, 0.001);  // Ki * integral = 0.1 * 400 = 40
}

TEST(PIDController, IntegralLimit) {
    PIDController pid(0.0, 1.0, 0.0, 1000, 100);

    // 尝试累积超过限制的积分
    for (int i = 0; i < 1000; ++i) {
        pid.update(100.0, 0.0);
    }

    // 积分应该被限制在 100
    double integral = pid.getIntegral();
    EXPECT_NEAR(integral, 100.0, 0.001);
}

TEST(PIDController, DerivativeGain) {
    PIDController pid(0.0, 0.0, 10.0, 1000, 500);

    pid.update(100.0, 0.0);   // 误差 = 100，微分 = 100
    double output = pid.update(150.0, 0.0);  // 误差 = 150，微分 = 50

    // Kd * derivative = 10 * 50 = 500
    EXPECT_NEAR(output, 500.0, 0.001);
}

TEST(PIDController, OutputLimit) {
    PIDController pid(100.0, 0.0, 0.0, 1000, 500);

    // 大误差，输出应该被限制
    double output = pid.update(100.0, 0.0);
    EXPECT_NEAR(output, 1000.0, 0.001);  // 被 max_output 限制
}

TEST(PIDController, NegativeOutput) {
    PIDController pid(1.0, 0.0, 0.0, 1000, 500);

    // 负误差应该产生负输出
    double output = pid.update(0.0, 100.0);
    EXPECT_NEAR(output, -100.0, 0.001);
}

TEST(PIDController, Reset) {
    PIDController pid(1.0, 0.0, 0.0, 1000, 100);  // Only Kp enabled for this test

    pid.update(100.0, 0.0);
    pid.update(100.0, 0.0);

    pid.reset();

    // Check state after reset (before next update)
    EXPECT_NEAR(pid.getIntegral(), 0.0, 0.001);
    EXPECT_NEAR(pid.getLastError(), 0.0, 0.001);

    // Now update and check output (should be only proportional term)
    double output = pid.update(100.0, 0.0);
    EXPECT_NEAR(output, 100.0, 0.001);  // Kp * error = 1.0 * 100 = 100
    EXPECT_NEAR(pid.getIntegral(), 100.0, 0.001);  // Integral accumulated from new update
}

TEST(PIDController, SetGains) {
    PIDController pid;
    pid.setGains(2.0, 0.5, 0.1);

    double kp, ki, kd;
    pid.getGains(kp, ki, kd);

    EXPECT_NEAR(kp, 2.0, 0.001);
    EXPECT_NEAR(ki, 0.5, 0.001);
    EXPECT_NEAR(kd, 0.1, 0.001);
}

TEST(PIDController, SetLimits) {
    PIDController pid;
    pid.setLimits(500, 500);  // max_output=500, max_integral=500

    // 检查内部限制已被更新（通过输出行为间接测试）
    pid.update(1000.0, 0.0);  // error=1000, integral=1000 -> clamped to 500
    EXPECT_NEAR(pid.getIntegral(), 500.0, 0.001);  // 被积分限制
}

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
