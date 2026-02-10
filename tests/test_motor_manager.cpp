/**
 * @file test_motor_manager.cpp
 * @brief 电机管理器单元测试
 * @author GM6020 C++ Port
 * @date 2026-02-10
 */

#include <gtest/gtest.h>
#include "ican_interface.hpp"

using namespace gm6020;

TEST(CanFactory, CreateMock) {
    auto mock = CanFactory::createMock();
    EXPECT_TRUE(mock != nullptr);
    EXPECT_EQ(mock->getTypeName(), "MockCAN");

    mock->init({"can0", 1000000});
    EXPECT_TRUE(mock->isConnected());

    mock->shutdown();
    EXPECT_FALSE(mock->isConnected());
}

TEST(CanFactory, CreateSocketCan) {
    auto can = CanFactory::createSocketCan();
    EXPECT_TRUE(can != nullptr);
    EXPECT_EQ(can->getTypeName(), "SocketCAN");
}

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
