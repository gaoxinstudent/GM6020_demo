/**
 * @file mouse_input.hpp
 * @brief 鼠标输入模块
 * @author GM6020 C++ Port
 * @date 2026-02-10
 */

#ifndef MOUSE_INPUT_HPP
#define MOUSE_INPUT_HPP

#include <cstdint>
#include <string>
#include <functional>

namespace gm6020 {

/**
 * @brief 鼠标事件类型
 */
enum class MouseEventType {
    MOTION,      // 移动
    BUTTON_PRESS, // 按键按下
    BUTTON_RELEASE, // 按键释放
    WHEEL        // 滚轮
};

/**
 * @brief 鼠标按键
 */
enum class MouseButton {
    LEFT = 272,
    RIGHT = 273,
    MIDDLE = 274,
    SIDE = 275,
    EXTRA = 276
};

/**
 * @brief 鼠标事件数据
 */
struct MouseEvent {
    MouseEventType type;
    int32_t dx;           // X方向移动
    int32_t dy;           // Y方向移动
    int32_t wheel;        // 滚轮值
    MouseButton button;   // 按键（仅按键事件有效）
    uint64_t timestamp;  // 时间戳
};

/**
 * @brief 鼠标输入设备
 */
class MouseInput {
public:
    using EventCallback = std::function<void(const MouseEvent&)>;

    explicit MouseInput(const std::string& device = "/dev/input/mice");
    ~MouseInput();

    // 禁止拷贝
    MouseInput(const MouseInput&) = delete;
    MouseInput& operator=(const MouseInput&) = delete;

    // 允许移动
    MouseInput(MouseInput&&) noexcept;
    MouseInput& operator=(MouseInput&&) noexcept;

    /**
     * @brief 打开指定设备，如果设备为空则自动检测
     * @param device 设备路径，如 "/dev/input/event9"，为空时自动检测
     * @return 是否成功
     */
    bool open(const std::string& device = "");

    /**
     * @brief 自动检测并打开第一个可用的鼠标设备
     * @return 是否成功
     */
    bool openAuto();

    /**
     * @brief 关闭设备
     */
    void close();

    /**
     * @brief 读取单个事件（阻塞）
     * @return 是否成功读取
     */
    bool readEvent(MouseEvent& event);

    /**
     * @brief 非阻塞读取（检查是否有事件）
     * @return 是否有事件可读
     */
    bool pollEvent(MouseEvent& event);

    /**
     * @brief 设置事件回调
     */
    void setCallback(EventCallback callback);

    /**
     * @brief 获取设备路径
     */
    std::string getDevicePath() const;

    /**
     * @brief 检查是否已连接
     */
    bool isConnected() const;

    /**
     * @brief 获取最后错误信息
     */
    std::string getLastError() const;

private:
    int fd_;
    std::string device_;
    EventCallback callback_;
    bool connected_;
    std::string last_error_;
};

} // namespace gm6020

#endif // MOUSE_INPUT_HPP
