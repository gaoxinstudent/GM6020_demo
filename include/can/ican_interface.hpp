/**
 * @file ican_interface.hpp
 * @brief CAN 接口抽象层
 * @details 定义统一的 CAN 通信接口，支持多后端实现
 * @author GM6020 C++ Port
 * @date 2026-02-10
 */

#ifndef ICAN_INTERFACE_HPP
#define ICAN_INTERFACE_HPP

#include "can_types.hpp"
#include <memory>

namespace gm6020 {

/**
 * @brief CAN 接口抽象基类
 * @details 定义统一的 CAN 通信接口，用于隔离不同 CAN 硬件的实现差异
 *
 * 使用示例:
 * @code
 * std::unique_ptr<ICanInterface> can;
 * can = std::make_unique<SocketCanAdapter>();
 * if (can->init({"can0", 1000000})) {
 *     can->send(0x205, data, 8);
 * }
 * @endcode
 */
class ICanInterface {
public:
    virtual ~ICanInterface() = default;

    /**
     * @brief 初始化 CAN 接口
     * @param config CAN 配置参数
     * @return 初始化成功返回 true
     */
    virtual bool init(const CanConfig& config) = 0;

    /**
     * @brief 发送 CAN 报文
     * @param id CAN 标识符 (11位标准帧)
     * @param data 数据指针 (最大 8 字节)
     * @param len 数据长度
     * @return 发送成功返回 true
     */
    virtual bool send(uint32_t id, const uint8_t* data, size_t len) = 0;

    /**
     * @brief 发送 CAN 报文 (便利重载)
     * @param msg 要发送的报文
     * @return 发送成功返回 true
     */
    virtual bool send(const CanMessage& msg) = 0;

    /**
     * @brief 接收 CAN 报文 (阻塞或超时)
     * @param msg 输出参数，接收到的报文
     * @param timeout_ms 超时时间 (毫秒)
     * @return 成功接收返回 true，超时返回 false
     */
    virtual bool receive(CanMessage& msg, uint32_t timeout_ms) = 0;

    /**
     * @brief 关闭接口并释放资源
     */
    virtual void shutdown() = 0;

    /**
     * @brief 检查接口是否已连接
     * @return 已连接返回 true
     */
    virtual bool isConnected() const = 0;

    /**
     * @brief 获取最后一次错误信息
     * @return 错误描述字符串
     */
    virtual std::string getLastError() const = 0;

    /**
     * @brief 获取接口类型名称
     * @return 接口类型描述
     */
    virtual std::string getTypeName() const = 0;
};

/**
 * @brief CAN 适配器工厂
 */
class CanFactory {
public:
    /**
     * @brief 创建 SocketCAN 适配器
     * @return 智能指针指向新创建的适配器
     */
    static std::unique_ptr<ICanInterface> createSocketCan();

    /**
     * @brief 创建 Mock CAN 适配器 (用于测试)
     * @return 智能指针指向新创建的适配器
     */
    static std::unique_ptr<ICanInterface> createMock();

    /**
     * @brief 根据名称创建适配器
     * @param type 适配器类型名称
     * @return 智能指针指向新创建的适配器，类型无效返回 nullptr
     */
    static std::unique_ptr<ICanInterface> create(const std::string& type);
};

} // namespace gm6020

#endif // ICAN_INTERFACE_HPP
