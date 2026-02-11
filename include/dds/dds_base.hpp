/**
 * @file dds_base.hpp
 * @brief DDS 基础架构头文件
 *
 * CycloneDDS-CXX 实现
 * 关键：使用 ::dds:: 前缀避免命名空间冲突
 *
 * @date 2024
 */

#ifndef DDS_BASE_HPP_
#define DDS_BASE_HPP_

#include <dds/dds.hpp>
#include <memory>
#include <optional>
#include <string>
#include <functional>
#include <atomic>
#include <thread>
#include <chrono>
#include <iostream>
#include <stdexcept>

namespace gm6020 {
namespace dds {

/**
 * @brief DDS 节点配置
 */
struct DDSConfig {
    std::string node_name;
    uint32_t domain_id;
    DDSConfig() : node_name("default"), domain_id(0) {}
    DDSConfig(const std::string& name, uint32_t domain)
        : node_name(name), domain_id(domain) {}
};

/**
 * @brief DDS 异常类
 */
class DDException : public std::runtime_error {
public:
    explicit DDException(const std::string& msg) : std::runtime_error(msg) {}
};

/**
 * @brief DDS 节点基类
 *
 * 关键：使用 ::dds:: 前缀引用 CycloneDDS-CXX 类型
 * 注意：Publisher 和 Subscriber 使用 std::optional 包装，因为它们的默认构造函数是 protected 的
 */
class DDSNode {
public:
    explicit DDSNode(const DDSConfig& cfg);
    virtual ~DDSNode();
    DDSNode(const DDSNode&) = delete;
    DDSNode& operator=(const DDSNode&) = delete;

    const std::string& name() const { return config_.node_name; }

    // 使用 ::dds:: 前缀
    const ::dds::domain::DomainParticipant& participant() const { return participant_; }
    const ::dds::pub::Publisher& publisher() const { return publisher_.value(); }
    const ::dds::sub::Subscriber& subscriber() const { return subscriber_.value(); }
    const DDSConfig& config() const { return config_; }

    // 创建 Topic 的辅助方法（设为 public 以供 Publisher/Subscriber 使用）
    template<typename T>
    ::dds::topic::Topic<T> createTopic(const std::string& topic_name) {
        return ::dds::topic::Topic<T>(participant_, topic_name);
    }

protected:
    DDSConfig config_;
    ::dds::domain::DomainParticipant participant_;
    std::optional<::dds::pub::Publisher> publisher_;
    std::optional<::dds::sub::Subscriber> subscriber_;
};

/**
 * @brief 发布者模板
 *
 * @tparam T 发布的数据类型
 */
template<typename T>
class Publisher {
public:
    Publisher(DDSNode& node, const std::string& topic_name,
             const ::dds::pub::qos::DataWriterQos& qos = ::dds::pub::qos::DataWriterQos())
        : topic_(node.createTopic<T>(topic_name))
        , writer_(node.publisher(), topic_, qos)
        , topic_name_(topic_name)
    {}

    void publish(const T& data) { writer_.write(data); }
    const std::string& topicName() const { return topic_name_; }

private:
    ::dds::topic::Topic<T> topic_;
    ::dds::pub::DataWriter<T> writer_;
    std::string topic_name_;
};

/**
 * @brief 订阅者模板
 *
 * @tparam T 订阅的数据类型
 */
template<typename T>
class Subscriber {
public:
    using Callback = std::function<void(const T&)>;

    Subscriber(DDSNode& node, const std::string& topic_name, Callback cb,
               const ::dds::sub::qos::DataReaderQos& qos = ::dds::sub::qos::DataReaderQos())
        : topic_(node.createTopic<T>(topic_name))
        , reader_(node.subscriber(), topic_, qos)
        , topic_name_(topic_name)
        , callback_(cb)
        , running_(false)
    {}

    ~Subscriber() { stop(); }

    void start() {
        if (running_.exchange(true)) return;
        thread_ = std::thread([this]() {
            while (running_) {
                try {
                    // take() 无参数返回 LoanedSamples<T>
                    auto samples = reader_.take();
                    for (auto it = samples.begin(); it != samples.end(); ++it) {
                        if (it->info().valid() && callback_) callback_(it->data());
                    }
                } catch (const ::dds::core::Exception& e) {
                    std::cerr << "DDS read error: " << e.what() << std::endl;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        });
    }

    void stop() {
        if (!running_.exchange(false)) return;
        if (thread_.joinable()) thread_.join();
    }

    bool readOne(T& data, int32_t timeout_ms = 1000) {
        auto samples = reader_.take();
        if (samples.begin() != samples.end() && samples.begin()->info().valid()) {
            data = samples.begin()->data();
            return true;
        }
        return false;
    }

    const std::string& topicName() const { return topic_name_; }

private:
    ::dds::topic::Topic<T> topic_;
    ::dds::sub::DataReader<T> reader_;
    std::string topic_name_;
    Callback callback_;
    std::atomic<bool> running_;
    std::thread thread_;
};

/**
 * @brief QoS 配置工具函数
 */
namespace qos {

inline ::dds::pub::qos::DataWriterQos reliableWriter() {
    ::dds::pub::qos::DataWriterQos qos;
    qos << ::dds::core::policy::Reliability(
        ::dds::core::policy::ReliabilityKind::RELIABLE,
        ::dds::core::Duration::from_millisecs(100));
    qos << ::dds::core::policy::History(
        ::dds::core::policy::HistoryKind::KEEP_LAST, 16);
    return qos;
}

inline ::dds::pub::qos::DataWriterQos bestEffortWriter() {
    ::dds::pub::qos::DataWriterQos qos;
    qos << ::dds::core::policy::Reliability(
        ::dds::core::policy::ReliabilityKind::BEST_EFFORT,
        ::dds::core::Duration::from_millisecs(100));
    qos << ::dds::core::policy::History(
        ::dds::core::policy::HistoryKind::KEEP_LAST, 32);
    return qos;
}

inline ::dds::sub::qos::DataReaderQos reliableReader() {
    ::dds::sub::qos::DataReaderQos qos;
    qos << ::dds::core::policy::Reliability(
        ::dds::core::policy::ReliabilityKind::RELIABLE,
        ::dds::core::Duration::from_millisecs(100));
    qos << ::dds::core::policy::History(
        ::dds::core::policy::HistoryKind::KEEP_LAST, 32);
    return qos;
}

inline ::dds::sub::qos::DataReaderQos bestEffortReader() {
    ::dds::sub::qos::DataReaderQos qos;
    qos << ::dds::core::policy::Reliability(
        ::dds::core::policy::ReliabilityKind::BEST_EFFORT,
        ::dds::core::Duration::from_millisecs(100));
    qos << ::dds::core::policy::History(
        ::dds::core::policy::HistoryKind::KEEP_LAST, 16);
    return qos;
}

}  // namespace qos

}  // namespace dds
}  // namespace gm6020

#endif  // DDS_BASE_HPP_
