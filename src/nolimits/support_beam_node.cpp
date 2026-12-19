#include "nolimits/supports.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/support.hpp"
#include "nolimits/terrain.hpp"

#include <cstdint>

namespace nolimits {
SupportBeamNode::SupportBeamNode(float position, BeamNodeType type)
    : relative_position(position > 0.0f ? (position < 1.0f ? position : 1.0f) : 0.0f), node_type(type) {
}

SupportBeamNode const* SupportBeamNode::query_as_beam_node() const {
    return this;
}

SelectableSupportComponent const* SupportBeamNode::query_selectable_component() const {
    return this;
}

Support const* SupportBeamNode::as_support() const {
    return this;
}

engine::Vector3<float> SupportBeamNode::position(SupportBeamFrames* frames) const {
    if (owner_beam == nullptr) {
        return {};
    }
    auto const relative = relative_position;
    engine::Vector3<float> start;
    engine::Vector3<float> end;
    if (relative == 1.0f) {
        owner_beam->end_positions(start, end, frames, nullptr, nullptr);
        return end;
    }
    owner_beam->end_positions(start, end, frames, nullptr, nullptr);
    if (relative == 0) {
        return start;
    }
    return {
        .x = (end.x - start.x) * relative + start.x,
        .y = (end.y - start.y) * relative + start.y,
        .z = (end.z - start.z) * relative + start.z,
    };
}

void SupportBeamNode::mark_nodes_changed() const {
    if (owner_beam == nullptr) {
        return;
    }
    auto* const owner_supports = owner_beam->owner_supports;
    if (owner_supports == nullptr) {
        return;
    }
    auto* const coaster = owner_supports->coaster;
    if (coaster == nullptr) {
        return;
    }
    std::uint32_t const changes = 0x4000;
    coaster->add_changes(changes);
}
}
