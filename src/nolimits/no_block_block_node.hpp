#pragma once

#include "nolimits/block_system.hpp"
#include "nolimits/station.hpp"

namespace nolimits {
struct BlockNode;

struct NoBlockBlockNode : BlockNode {
    using BlockNode::BlockNode;
    bool request_enter_from_previous(NLTrain* train, BlockVisits& visits, BlockNode* previous, bool query_only) override;
    bool request_enter_from_next(NLTrain* train, BlockVisits& visits, BlockNode* next, bool query_only) override;
    void cancel_approach(BlockVisits& visits, BlockNode* caller) override;
};
}
