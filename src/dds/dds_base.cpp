/**
 * @file dds_base.cpp
 * @brief DDS 基础架构实现
 */

#include "dds/dds_base.hpp"

namespace gm6020 {
namespace dds {

DDSNode::DDSNode(const DDSConfig& cfg)
    : config_(cfg)
    , participant_(::dds::domain::DomainParticipant(cfg.domain_id))
    , pub_(participant_)
    , sub_(participant_)
{}

DDSNode::~DDSNode() {
    try {
        pub_.close();
        sub_.close();
        participant_.close();
    } catch (...) {}
}

}  // namespace dds
}  // namespace gm6020
