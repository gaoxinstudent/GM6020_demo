/**
 * @file can_factory.cpp
 * @brief CAN 适配器工厂实现
 * @author GM6020 C++ Port
 * @date 2026-02-10
 */

#include "ican_interface.hpp"
#include <memory>
#include <unordered_map>
#include <functional>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <net/if.h>
#include <linux/can.h>
#include <linux/can/netlink.h>
#include <linux/can/raw.h>
#include <unistd.h>
#include <cstring>
#include <cerrno>
#include <queue>
#include <mutex>

namespace gm6020 {

// 前向声明
class SocketCanAdapter;
class MockCanAdapter;

// 工厂注册表
namespace {
    std::unordered_map<std::string, std::function<std::unique_ptr<ICanInterface>()>>& getRegistry() {
        static std::unordered_map<std::string, std::function<std::unique_ptr<ICanInterface>()>> registry;
        return registry;
    }

    // 自动注册辅助类
    class FactoryRegistrar {
    public:
        FactoryRegistrar(const std::string& type,
                        std::function<std::unique_ptr<ICanInterface>()> creator) {
            getRegistry()[type] = std::move(creator);
        }
    };
}

std::unique_ptr<ICanInterface> CanFactory::createSocketCan() {
    return create("socketcan");
}

std::unique_ptr<ICanInterface> CanFactory::createMock() {
    return create("mock");
}

std::unique_ptr<ICanInterface> CanFactory::create(const std::string& type) {
    auto& registry = getRegistry();
    auto it = registry.find(type);
    if (it != registry.end()) {
        return it->second();
    }
    return nullptr;
}

// ========== SocketCanAdapter 定义 ==========

class SocketCanAdapter : public ICanInterface {
public:
    SocketCanAdapter() : socket_fd_(-1), connected_(false) {}

    ~SocketCanAdapter() override {
        shutdown();
    }

    bool init(const CanConfig& config) override;
    bool send(uint32_t id, const uint8_t* data, size_t len) override;
    bool send(const CanMessage& msg) override;
    bool receive(CanMessage& msg, uint32_t timeout_ms) override;
    void shutdown() override;
    bool isConnected() const override;
    std::string getLastError() const override;
    std::string getTypeName() const override;

private:
    int socket_fd_;
    bool connected_;
    CanConfig config_;
    std::string last_error_;
};

bool SocketCanAdapter::init(const CanConfig& config) {
    if (connected_) shutdown();
    config_ = config;

    socket_fd_ = socket(PF_CAN, SOCK_RAW, CAN_RAW);
    if (socket_fd_ < 0) {
        last_error_ = "Failed to create socket: " + std::string(strerror(errno));
        return false;
    }

    struct ifreq ifr;
    std::strncpy(ifr.ifr_name, config_.channel.c_str(), IFNAMSIZ - 1);
    ifr.ifr_name[IFNAMSIZ - 1] = '\0';

    if (ioctl(socket_fd_, SIOCGIFINDEX, &ifr) < 0) {
        last_error_ = "Failed to get interface index: " + std::string(strerror(errno));
        close(socket_fd_);
        socket_fd_ = -1;
        return false;
    }

    struct sockaddr_can addr;
    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;

    if (bind(socket_fd_, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
        last_error_ = "Failed to bind socket: " + std::string(strerror(errno));
        close(socket_fd_);
        socket_fd_ = -1;
        return false;
    }

    if (config_.loopback) {
        int loopback = 1;
        setsockopt(socket_fd_, SOL_CAN_RAW, CAN_RAW_LOOPBACK, &loopback, sizeof(loopback));
    }

    connected_ = true;
    return true;
}

bool SocketCanAdapter::send(uint32_t id, const uint8_t* data, size_t len) {
    if (!connected_ || socket_fd_ < 0) {
        last_error_ = "Not connected";
        return false;
    }
    if (len > 8) {
        last_error_ = "Data length exceeds 8 bytes";
        return false;
    }

    struct can_frame frame;
    frame.can_id = id;
    frame.can_dlc = static_cast<unsigned char>(len);
    std::memcpy(frame.data, data, len);

    ssize_t nbytes = write(socket_fd_, &frame, sizeof(frame));
    if (nbytes != sizeof(frame)) {
        last_error_ = "Failed to send frame: " + std::string(strerror(errno));
        return false;
    }
    return true;
}

bool SocketCanAdapter::send(const CanMessage& msg) {
    return send(msg.id, msg.data.data(), msg.data.size());
}

bool SocketCanAdapter::receive(CanMessage& msg, uint32_t timeout_ms) {
    if (!connected_ || socket_fd_ < 0) {
        last_error_ = "Not connected";
        return false;
    }

    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    setsockopt(socket_fd_, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    struct can_frame frame;
    ssize_t nbytes = read(socket_fd_, &frame, sizeof(frame));

    if (nbytes < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) return false;
        last_error_ = "Failed to receive: " + std::string(strerror(errno));
        return false;
    }

    msg.id = frame.can_id;
    msg.data.assign(frame.data, frame.data + frame.can_dlc);
    msg.is_extended = (frame.can_id & CAN_EFF_FLAG);
    return true;
}

void SocketCanAdapter::shutdown() {
    if (socket_fd_ >= 0) {
        close(socket_fd_);
        socket_fd_ = -1;
    }
    connected_ = false;
}

bool SocketCanAdapter::isConnected() const {
    return connected_;
}

std::string SocketCanAdapter::getLastError() const {
    return last_error_;
}

std::string SocketCanAdapter::getTypeName() const {
    return "SocketCAN";
}

// ========== MockCanAdapter 定义 ==========

class MockCanAdapter : public ICanInterface {
public:
    MockCanAdapter() : connected_(false), message_counter_(0) {}

    bool init(const CanConfig& config) override {
        config_ = config;
        connected_ = true;
        return true;
    }

    bool send(uint32_t id, const uint8_t* data, size_t len) override;
    bool send(const CanMessage& msg) override;
    bool receive(CanMessage& msg, uint32_t timeout_ms) override;
    void shutdown() override;
    bool isConnected() const override;
    std::string getLastError() const override;
    std::string getTypeName() const override;

    // Mock 专用接口
    void injectMotorFeedback(uint8_t motor_id, uint16_t raw_angle,
                            int16_t speed_rpm, int16_t current,
                            uint8_t temperature = 25);
    void injectMessage(const CanMessage& msg);
    void clear();
    std::vector<CanMessage> getSendHistory() const;
    size_t getRecvQueueSize() const;

private:
    uint32_t getMotorFeedbackId(uint8_t motor_id);

    bool connected_;
    bool auto_msg_enabled_{false};
    uint64_t message_counter_;
    CanConfig config_;
    std::string last_error_;
    std::queue<CanMessage> recv_queue_;
    std::queue<CanMessage> send_history_;
    std::queue<CanMessage> auto_messages_;
    mutable std::mutex mutex_;
};

uint32_t MockCanAdapter::getMotorFeedbackId(uint8_t motor_id) {
    if (motor_id >= 1 && motor_id <= 4) {
        return 0x205 + (motor_id - 1);
    }
    return 0x209 + (motor_id - 5);
}

bool MockCanAdapter::send(uint32_t id, const uint8_t* data, size_t len) {
    if (!connected_) {
        last_error_ = "Not connected";
        return false;
    }
    if (len > 8) {
        last_error_ = "Data length exceeds 8 bytes";
        return false;
    }

    CanMessage msg(id, len);
    std::memcpy(msg.data.data(), data, len);
    msg.timestamp = ++message_counter_;

    std::lock_guard<std::mutex> lock(mutex_);
    send_history_.push(msg);
    return true;
}

bool MockCanAdapter::send(const CanMessage& msg) {
    return send(msg.id, msg.data.data(), msg.data.size());
}

bool MockCanAdapter::receive(CanMessage& msg, uint32_t timeout_ms) {
    (void)timeout_ms;
    std::lock_guard<std::mutex> lock(mutex_);

    if (recv_queue_.empty()) {
        if (auto_msg_enabled_ && !auto_messages_.empty()) {
            msg = auto_messages_.front();
            auto_messages_.pop();
            return true;
        }
        return false;
    }

    msg = recv_queue_.front();
    recv_queue_.pop();
    return true;
}

void MockCanAdapter::shutdown() {
    connected_ = false;
    std::lock_guard<std::mutex> lock(mutex_);
    recv_queue_ = {};
    send_history_ = {};
}

bool MockCanAdapter::isConnected() const {
    return connected_;
}

std::string MockCanAdapter::getLastError() const {
    return last_error_;
}

std::string MockCanAdapter::getTypeName() const {
    return "MockCAN";
}

void MockCanAdapter::injectMotorFeedback(uint8_t motor_id, uint16_t raw_angle,
                                         int16_t speed_rpm, int16_t current,
                                         uint8_t temperature) {
    std::lock_guard<std::mutex> lock(mutex_);

    CanMessage msg;
    msg.id = getMotorFeedbackId(motor_id);
    msg.data.resize(8);
    msg.data[0] = (raw_angle >> 8) & 0xFF;
    msg.data[1] = raw_angle & 0xFF;
    msg.data[2] = (speed_rpm >> 8) & 0xFF;
    msg.data[3] = speed_rpm & 0xFF;
    msg.data[4] = (current >> 8) & 0xFF;
    msg.data[5] = current & 0xFF;
    msg.data[6] = temperature;
    msg.data[7] = 0;

    recv_queue_.push(msg);
}

void MockCanAdapter::injectMessage(const CanMessage& msg) {
    std::lock_guard<std::mutex> lock(mutex_);
    recv_queue_.push(msg);
}

void MockCanAdapter::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    recv_queue_ = {};
    send_history_ = {};
    while (!auto_messages_.empty()) auto_messages_.pop();
}

std::vector<CanMessage> MockCanAdapter::getSendHistory() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<CanMessage> result;
    std::queue<CanMessage> temp = send_history_;
    while (!temp.empty()) {
        result.push_back(temp.front());
        temp.pop();
    }
    return result;
}

size_t MockCanAdapter::getRecvQueueSize() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return recv_queue_.size();
}

// 注册适配器到工厂
namespace {
    FactoryRegistrar socketcan_register("socketcan", []() {
        return std::make_unique<SocketCanAdapter>();
    });
    FactoryRegistrar mock_register("mock", []() {
        return std::make_unique<MockCanAdapter>();
    });
}

} // namespace gm6020
