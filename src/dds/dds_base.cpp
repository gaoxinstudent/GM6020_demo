/**
 * @file dds_base.cpp
 * @brief DDS 基础架构实现
 *
 * @date 2024
 */

#include "dds/dds_base.hpp"

namespace gm6020 {
namespace dds {

DDSNode::DDSNode(const DDSConfig& cfg)
    : config_(cfg)
    , participant_(::dds::domain::DomainParticipant(cfg.domain_id))
{
    // CycloneDDS-CXX: Publisher 和 Subscriber 默认构造函数是 protected 的
    // 使用 std::optional 的 emplace 方法来构造
    publisher_.emplace(participant_);
    subscriber_.emplace(participant_);
}

DDSNode::~DDSNode() {
    try {
        if (publisher_.has_value()) publisher_->close();
        if (subscriber_.has_value()) subscriber_->close();
        participant_.close();
    } catch (...) {}
}

}  // namespace dds
}  // namespace gm6020
