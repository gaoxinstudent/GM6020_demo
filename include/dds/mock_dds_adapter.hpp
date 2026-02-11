/**
 * @file mock_dds_adapter.hpp
 * @brief Mock DDS 适配器头文件
 *
 * 用于单元测试的内存队列模拟 DDS 通信
 * 提供与真实 DDS 相同的接口，但使用线程安全的内存队列
 *
 * @date 2024
 * @author GM6020 Project
 */

#ifndef MOCK_DDS_ADAPTER_HPP_
#define MOCK_DDS_ADAPTER_HPP_

#include <queue>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <thread>
#include <chrono>
#include <functional>
#include <vector>
#include <iostream>
#include <memory>

namespace gm6020 {
namespace dds {
namespace mock {

/**
 * @brief 线程安全的队列模板
 */
template<typename T>
class ThreadSafeQueue {
public:
    /**
     * @brief 推送元素
     */
    void push(const T& item) {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push(item);
        cv_.notify_one();
    }

    /**
     * @brief 尝试弹出元素（非阻塞）
     * @return true 成功获取元素
     */
    bool try_pop(T& item) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (queue_.empty()) {
            return false;
        }
        item = queue_.front();
        queue_.pop();
        return true;
    }

    /**
     * @brief 等待并弹出元素（阻塞）
     * @param timeout_ms 超时时间(毫秒)
     * @return true 成功获取元素
     */
    bool wait_pop(T& item, int32_t timeout_ms = 1000) {
        std::unique_lock<std::mutex> lock(mutex_);
        if (cv_.wait_for(lock, std::chrono::milliseconds(timeout_ms),
                         [this] { return !queue_.empty(); })) {
            item = queue_.front();
            queue_.pop();
            return true;
        }
        return false;
    }

    /**
     * @brief 检查队列是否为空
     */
    bool empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.empty();
    }

    /**
     * @brief 获取队列大小
     */
    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size();
    }

    /**
     * @brief 清空队列
     */
    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        while (!queue_.empty()) {
            queue_.pop();
        }
    }

private:
    std::queue<T> queue_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
};

/**
 * @brief Mock 发布者
 *
 * 内存中发布消息到队列
 */
template<typename T>
class MockPublisher {
public:
    using CallbackType = std::function<void(const T&)>;

    /**
     * @brief 构造函数
     * @param name 发布者名称（用于调试）
     */
    explicit MockPublisher(const std::string& name = "MockPublisher")
        : name_(name)
    {}

    /**
     * @brief 发布消息
     */
    void publish(const T& data) {
        queue_.push(data);
    }

    /**
     * @brief 获取队列引用（用于测试）
     */
    ThreadSafeQueue<T>& getQueue() { return queue_; }

    /**
     * @brief 获取已发布消息数量
     */
    size_t getPublishedCount() const { return queue_.size(); }

private:
    std::string name_;
    ThreadSafeQueue<T> queue_;
};

/**
     * @brief Mock 订阅者
 *
 * 从队列中接收消息并调用回调
 */
template<typename T>
class MockSubscriber {
public:
    using CallbackType = std::function<void(const T&)>;

    /**
     * @brief 构造函数
     * @param name 订阅者名称
     * @param callback 消息回调
     */
    MockSubscriber(const std::string& name, CallbackType callback)
        : name_(name)
        , callback_(callback)
        , running_(false)
    {}

    /**
     * @brief 析构函数
     */
    ~MockSubscriber() { stop(); }

    /**
     * @brief 启动异步接收
     */
    void start() {
        if (running_.exchange(true)) {
            return;
        }
        receive_thread_ = std::thread(&MockSubscriber::receiveLoop, this);
    }

    /**
     * @brief 停止异步接收
     */
    void stop() {
        if (!running_.exchange(false)) {
            return;
        }
        if (receive_thread_.joinable()) {
            receive_thread_.join();
        }
    }

    /**
     * @brief 同步读取一条消息
     */
    bool readOne(T& data, int32_t timeout_ms = 1000) {
        return queue_.wait_pop(data, timeout_ms);
    }

    /**
     * @brief 读取所有可用消息
     */
    std::vector<T> readAll() {
        std::vector<T> result;
        T item;
        while (queue_.try_pop(item)) {
            result.push_back(item);
        }
        return result;
    }

    /**
     * @brief 连接到发布者
     */
    void connect(MockPublisher<T>& publisher) {
        publishers_.push_back(&publisher);
    }

    /**
     * @brief 从发布者获取消息
     */
    void pollFromPublishers() {
        for (auto* pub : publishers_) {
            T item;
            while (pub->getQueue().try_pop(item)) {
                if (callback_) {
                    callback_(item);
                }
                received_count_++;
            }
        }
    }

    /**
     * @brief 获取已接收消息数量
     */
    size_t getReceivedCount() const { return received_count_; }

private:
    std::string name_;
    CallbackType callback_;
    std::atomic<bool> running_;
    std::thread receive_thread_;
    ThreadSafeQueue<T> queue_;
    std::vector<MockPublisher<T>*> publishers_;
    std::atomic<size_t> received_count_{0};

    void receiveLoop() {
        while (running_) {
            pollFromPublishers();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
};

/**
 * @brief DDS 模拟环境
 *
 * 提供完整的 DDS 通信模拟：
 * - 自动连接发布者和订阅者
 * - 消息路由
 * - 消息计数和验证
 */
class MockDDSEnvironment {
public:
    /**
     * @brief 获取单例实例
     */
    static MockDDSEnvironment& instance() {
        static MockDDSEnvironment env;
        return env;
    }

    /**
     * @brief 重置环境
     */
    void reset() {
        std::lock_guard<std::mutex> lock(mutex_);
        publishers_.clear();
        subscribers_.clear();
        message_log_.clear();
    }

    /**
     * @brief 创建 Mock 发布者
     */
    template<typename T>
    std::shared_ptr<MockPublisher<T>> createPublisher(const std::string& name) {
        auto pub = std::make_shared<MockPublisher<T>>(name);
        std::lock_guard<std::mutex> lock(mutex_);
        publishers_[name] = pub;
        return pub;
    }

    /**
     * @brief 创建 Mock 订阅者
     */
    template<typename T>
    std::shared_ptr<MockSubscriber<T>> createSubscriber(
        const std::string& name,
        typename MockSubscriber<T>::CallbackType callback) {
        auto sub = std::make_shared<MockSubscriber<T>>(name, callback);
        std::lock_guard<std::mutex> lock(mutex_);
        subscribers_[name] = sub;
        return sub;
    }

    /**
     * @brief 连接发布者和订阅者
     */
    template<typename T>
    void connect(MockPublisher<T>& pub, MockSubscriber<T>& sub) {
        sub.connect(pub);
    }

    /**
     * @brief 启动所有订阅者
     */
    void startAll() {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& pair : subscribers_) {
            // 这里需要运行时类型检查，实际使用时可改进
        }
    }

    /**
     * @brief 停止所有订阅者
     */
    void stopAll() {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& pair : subscribers_) {
            // 这里需要运行时类型检查，实际使用时可改进
        }
    }

    /**
     * @brief 记录消息
     */
    void logMessage(const std::string& type, const std::string& data) {
        std::lock_guard<std::mutex> lock(mutex_);
        message_log_.push_back({type, data});
    }

    /**
     * @brief 获取消息日志
     */
    const std::vector<std::pair<std::string, std::string>>& getMessageLog() const {
        return message_log_;
    }

private:
    MockDDSEnvironment() = default;

    std::mutex mutex_;
    std::unordered_map<std::string, void*> publishers_;
    std::unordered_map<std::string, void*> subscribers_;
    std::vector<std::pair<std::string, std::string>> message_log_;
};

/**
 * @brief DDS 测试夹具
 *
 * 用于测试用例的辅助类：
 * - 自动创建和连接发布者/订阅者
 * - 自动启动和停止
 * - 消息计数和验证
 */
template<typename PubType, typename SubType>
class DDSTestFixture {
public:
    using Publisher = MockPublisher<PubType>;
    using Subscriber = MockSubscriber<SubType>;

    /**
     * @brief 构造函数
     * @param pub_name 发布者名称
     * @param sub_name 订阅者名称
     * @param callback 订阅回调
     */
    DDSTestFixture(const std::string& pub_name,
                   const std::string& sub_name,
                   typename Subscriber::CallbackType callback)
        : publisher_(std::make_shared<Publisher>(pub_name))
        , subscriber_(std::make_shared<Subscriber>(sub_name, callback))
    {
        publisher_->getQueue().clear();
    }

    /**
     * @brief 启动测试
     */
    void start() {
        subscriber_->connect(*publisher_);
        subscriber_->start();
    }

    /**
     * @brief 停止测试
     */
    void stop() {
        subscriber_->stop();
    }

    /**
     * @brief 发布消息
     */
    void publish(const PubType& data) {
        publisher_->publish(data);
    }

    /**
     * @brief 读取一条消息
     */
    bool readOne(SubType& data, int32_t timeout_ms = 1000) {
        return subscriber_->readOne(data, timeout_ms);
    }

    /**
     * @brief 读取所有消息
     */
    std::vector<SubType> readAll() {
        return subscriber_->readAll();
    }

    /**
     * @brief 获取发布计数
     */
    size_t publishedCount() const { return publisher_->getPublishedCount(); }

    /**
     * @brief 获取接收计数
     */
    size_t receivedCount() const { return subscriber_->getReceivedCount(); }

    /**
     * @brief 获取发布者
     */
    std::shared_ptr<Publisher> publisher() { return publisher_; }

    /**
     * @brief 获取订阅者
     */
    std::shared_ptr<Subscriber> subscriber() { return subscriber_; }

private:
    std::shared_ptr<Publisher> publisher_;
    std::shared_ptr<Subscriber> subscriber_;
};

}  // namespace mock
}  // namespace dds
}  // namespace gm6020

#endif  // MOCK_DDS_ADAPTER_HPP_
