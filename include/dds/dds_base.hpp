/**
 * @file dds_base.hpp
 * @brief DDS 基础架构头文件 (简化版)
 */

#ifndef DDS_BASE_HPP_
#define DDS_BASE_HPP_

#include <dds/dds.hpp>
#include <memory>
#include <string>
#include <functional>
#include <atomic>
#include <thread>
#include <chrono>
#include <iostream>
#include <stdexcept>

namespace gm6020 {
namespace dds {

struct DDSConfig {
    std::string node_name;
    uint32_t domain_id;
    DDSConfig() : node_name("default"), domain_id(0) {}
};

class DDException : public std::runtime_error {
public:
    explicit DDException(const std::string& msg) : std::runtime_error(msg) {}
};

class DDSNode {
public:
    explicit DDSNode(const DDSConfig& cfg);
    virtual ~DDSNode();
    DDSNode(const DDSNode&) = delete;
    DDSNode& operator=(const DDSNode&) = delete;

    const std::string& name() const { return config_.node_name; }
    ::dds::domain::DomainParticipant participant() const { return participant_; }
    ::dds::pub::Publisher publisher() const { return pub_; }
    ::dds::sub::Subscriber subscriber() const { return sub_; }
    const DDSConfig& config() const { return config_; }

protected:
    DDSConfig config_;
    ::dds::domain::DomainParticipant participant_;
    ::dds::pub::Publisher pub_;
    ::dds::sub::Subscriber sub_;

    template<typename T>
    ::dds::topic::Topic<T> createTopic(const std::string& topic_name) {
        return ::dds::topic::Topic<T>(participant_, topic_name);
    }
};

}  // namespace dds
}  // namespace gm6020

#endif  // DDS_BASE_HPP_
