#include "nolimits/supports.hpp"

#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/support.hpp"
#include "nolimits/terrain.hpp"

namespace nolimits {
engine::Vector3<float> SupportFreeNode::position(SupportBeamFrames*) const {
    return free_position;
}

SupportFreeNode::SupportFreeNode(Supports* supports, engine::Vector3<float> const& position) : free_position(position), owner_supports(supports) {
}

SupportFreeNode const* SupportFreeNode::query_as_free_node() const {
    return this;
}

SelectableSupportComponent const* SupportFreeNode::query_selectable_component() const {
    return this;
}

Support const* SupportFreeNode::as_support() const {
    return this;
}

void SupportFreeNode::set_position(engine::Vector3<float> const& position) {
    free_position = position;
}
}
