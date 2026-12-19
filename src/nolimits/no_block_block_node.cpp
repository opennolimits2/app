#include "nolimits/no_block_block_node.hpp"

#include "engine/allege.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/train.hpp"

#include <algorithm>
#include <vector>

namespace nolimits {
bool NoBlockBlockNode::request_enter_from_previous(NLTrain* train, BlockVisits& visits, BlockNode*, bool query_only) {
    ASSERT(train != nullptr);
    if (!next_nodes.empty() && next_nodes[0] != nullptr) {
        return next_nodes[0]->request_enter_from_previous(train, visits, this, query_only);
    }
    if (mode == BlockMode::automatic) {
        coaster->add_error("Deadlock situation detected. A block has no following block.");
    }
    return false;
}

bool NoBlockBlockNode::request_enter_from_next(NLTrain* train, BlockVisits& visits, BlockNode*, bool query_only) {
    ASSERT(train != nullptr);
    if (mode != BlockMode::manual) {
        return false;
    }
    if (prev_nodes.empty() || prev_nodes[0] == nullptr) {
        return false;
    }
    return prev_nodes[0]->request_enter_from_next(train, visits, this, query_only);
}

void NoBlockBlockNode::cancel_approach(BlockVisits& visits, BlockNode*) {
    if (next_nodes.empty()) {
        return;
    }
    auto* next = next_nodes[0];
    for (auto const& visit : visits) {
        if (visit.node == next && visit.track == 0) {
            return;
        }
    }
    visits.push_back({.node = next});
    next->cancel_approach(visits, this);
}
}
