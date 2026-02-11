/**
 * @file mouse_input.cpp
 * @brief 鼠标输入模块实现
 * @author GM6020 C++ Port
 * @date 2026-02-10
 */

#include "input/mouse_input.hpp"
#include <fcntl.h>
#include <unistd.h>
#include <linux/input.h>
#include <sys/time.h>
#include <cstring>
#include <cerrno>
#include <iostream>
#include <dirent.h>
#include <vector>

namespace gm6020 {

// DDS 兼容的事件类型常量
constexpr uint8_t DDS_MOUSE_EVENT_MOTION = 0;
constexpr uint8_t DDS_MOUSE_EVENT_WHEEL = 1;
constexpr uint8_t DDS_MOUSE_EVENT_BUTTON_PRESS = 2;
constexpr uint8_t DDS_MOUSE_EVENT_BUTTON_RELEASE = 3;

MouseInput::MouseInput(const std::string& device)
    : fd_(-1)
    , device_(device)
    , callback_(nullptr)
    , connected_(false)
    , last_error_("") {}

MouseInput::~MouseInput() {
    close();
}

MouseInput::MouseInput(MouseInput&& other) noexcept
    : fd_(other.fd_)
    , device_(std::move(other.device_))
    , callback_(std::move(other.callback_))
    , connected_(other.connected_)
    , last_error_(std::move(other.last_error_)) {
    other.fd_ = -1;
    other.connected_ = false;
}

MouseInput& MouseInput::operator=(MouseInput&& other) noexcept {
    if (this != &other) {
        close();
        fd_ = other.fd_;
        device_ = std::move(other.device_);
        callback_ = std::move(other.callback_);
        connected_ = other.connected_;
        last_error_ = std::move(other.last_error_);
        other.fd_ = -1;
        other.connected_ = false;
    }
    return *this;
}

bool MouseInput::open(const std::string& device) {
    // 如果指定了设备，使用指定设备
    if (!device.empty()) {
        if (connected_) {
            close();
        }
        device_ = device;

        fd_ = ::open(device_.c_str(), O_RDONLY | O_NONBLOCK);
        if (fd_ < 0) {
            last_error_ = "Failed to open " + device_ + ": " + std::strerror(errno);
            return false;
        }

        // 获取设备名称
        char name[256];
        if (ioctl(fd_, EVIOCGNAME(sizeof(name)), name) >= 0) {
            std::cout << "Mouse device: " << name << std::endl;
        }

        connected_ = true;
        return true;
    }

    // 空设备路径时自动检测
    return openAuto();
}

bool MouseInput::openAuto() {
    // 优先尝试 by-id 下的鼠标设备
    std::vector<std::string> candidates = {
        "/dev/input/by-id/usb-18f8_USB_GAMING_MOUSE-mouse",
        "/dev/input/by-id/usb-18f8_USB_GAMING_MOUSE-event-mouse",
        "/dev/input/mice",
        "/dev/input/mouse2",
        "/dev/input/mouse1",
        "/dev/input/mouse0",
    };

    // 自动扫描 /dev/input/event* 设备
    DIR* dir = opendir("/dev/input");
    if (dir) {
        struct dirent* entry;
        while ((entry = readdir(dir)) != nullptr) {
            std::string name = entry->d_name;
            if (name.substr(0, 5) == "event") {
                candidates.push_back("/dev/input/" + name);
            }
        }
        closedir(dir);
    }

    // 尝试打开每个候选设备
    for (const auto& candidate : candidates) {
        int fd = ::open(candidate.c_str(), O_RDONLY | O_NONBLOCK);
        if (fd >= 0) {
            // 检查是否是鼠标设备（支持相对事件）
            unsigned long ev_bits[EV_MAX / sizeof(unsigned long) + 1] = {0};
            if (ioctl(fd, EVIOCGBIT(0, sizeof(ev_bits)), ev_bits) >= 0) {
                bool has_rel = (ev_bits[EV_REL / 64] >> (EV_REL % 64)) & 1;
                bool has_key = (ev_bits[EV_KEY / 64] >> (EV_KEY % 64)) & 1;

                if (has_rel && has_key) {
                    // 获取设备名称
                    char dev_name[256] = {0};
                    ioctl(fd, EVIOCGNAME(sizeof(dev_name)), dev_name);

                    fd_ = fd;
                    device_ = candidate;
                    connected_ = true;
                    std::cout << "Auto-detected mouse: " << dev_name
                              << " -> " << device_ << std::endl;
                    return true;
                }
            }
            ::close(fd);
        }
    }

    last_error_ = "No mouse device found";
    return false;
}

void MouseInput::close() {
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
    connected_ = false;
}

bool MouseInput::readEvent(MouseEvent& event) {
    if (!connected_ || fd_ < 0) {
        last_error_ = "Not connected";
        return false;
    }

    struct input_event ev;
    ssize_t nbytes = ::read(fd_, &ev, sizeof(ev));

    if (nbytes < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return false;  // 无数据
        }
        last_error_ = std::string("Read failed: ") + std::strerror(errno);
        return false;
    }

    if (nbytes != sizeof(ev)) {
        last_error_ = "Partial read";
        return false;
    }

    // 填充事件
    event.timestamp = ev.time.tv_sec * 1000ULL + ev.time.tv_usec / 1000ULL;
    event.dx = 0;
    event.dy = 0;
    event.wheel = 0;
    event.button = MouseButton::LEFT;
    event.type = static_cast<MouseEventType>(DDS_MOUSE_EVENT_MOTION);  // 默认

    switch (ev.type) {
        case EV_REL:
            if (ev.code == REL_X) {
                event.type = static_cast<MouseEventType>(DDS_MOUSE_EVENT_MOTION);
                event.dx = ev.value;
            } else if (ev.code == REL_Y) {
                event.type = static_cast<MouseEventType>(DDS_MOUSE_EVENT_MOTION);
                event.dy = ev.value;
            } else if (ev.code == REL_WHEEL) {
                event.type = static_cast<MouseEventType>(DDS_MOUSE_EVENT_WHEEL);
                event.wheel = ev.value;
            }
            break;

        case EV_KEY:
            if (ev.value == 1) {
                event.type = static_cast<MouseEventType>(DDS_MOUSE_EVENT_BUTTON_PRESS);
            } else if (ev.value == 0) {
                event.type = static_cast<MouseEventType>(DDS_MOUSE_EVENT_BUTTON_RELEASE);
            }
            if (ev.code >= 272 && ev.code <= 276) {
                event.button = static_cast<MouseButton>(ev.code);
            }
            break;

        default:
            return false;  // 忽略其他事件
    }

    // 调用回调（仅非运动事件）
    if (callback_ && event.type != static_cast<MouseEventType>(DDS_MOUSE_EVENT_MOTION)) {
        callback_(event);
    }

    return true;
}

bool MouseInput::pollEvent(MouseEvent& event) {
    return readEvent(event);
}

void MouseInput::setCallback(EventCallback callback) {
    callback_ = std::move(callback);
}

std::string MouseInput::getDevicePath() const {
    return device_;
}

bool MouseInput::isConnected() const {
    return connected_;
}

std::string MouseInput::getLastError() const {
    return last_error_;
}

} // namespace gm6020
