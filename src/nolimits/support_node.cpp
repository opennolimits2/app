#include "nolimits/supports.hpp"

#include "engine/allege.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/wood_magic.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nolimits {
Support* SupportNode::dependency_key() {
    auto const* const rail_node = query_as_rail_node();
    if (rail_node == nullptr) {
        return this;
    }
    return const_cast<SupportRailConnector*>(rail_node->owner_rail_connector);
}

std::int32_t SupportNode::attached_beam_count() const {
    auto count = 0;
    for (auto const* beam = cache_first_attached_beam; beam != nullptr; ++count) {
        if (beam->start_node == this) {
            beam = beam->cache_next_attached_beam_at_start_node;
            continue;
        }
        ASSERT(beam->end_node == this);
        beam = beam->cache_next_attached_beam_at_end_node;
    }
    return count;
}

SupportBeam* SupportNode::attached_beam(std::int32_t index) const {
    ASSERT(index >= 0);
    auto* beam = cache_first_attached_beam;
    ASSERT(beam != nullptr);
    for (auto remaining = static_cast<std::uint32_t>(index) + 1u;;) {
        if (--remaining == 0) {
            return beam;
        }
        if (beam->start_node == this) {
            beam = beam->cache_next_attached_beam_at_start_node;
        } else {
            ASSERT(beam->end_node == this);
            beam = beam->cache_next_attached_beam_at_end_node;
        }
        ASSERT(beam != nullptr);
    }
}

void SupportNode::attach_beam_to_cache(SupportBeam* beam) {
    auto const* const start = beam->start_node;
    auto const* const end = beam->end_node;
    if (start == this) {
        ASSERT(end == this || beam->cache_next_attached_beam_at_start_node == nullptr);
        if (cache_first_attached_beam != nullptr) {
            beam->cache_next_attached_beam_at_start_node = cache_first_attached_beam;
        }
        cache_first_attached_beam = beam;
        return;
    }
    ASSERT(end == this);
    ASSERT(beam->cache_next_attached_beam_at_end_node == nullptr);
    if (cache_first_attached_beam != nullptr) {
        beam->cache_next_attached_beam_at_end_node = cache_first_attached_beam;
    }
    cache_first_attached_beam = beam;
}

SupportNode const* SupportNode::query_as_node() const {
    return this;
}

SupportFooterNode const* SupportNode::query_as_footer_node() const {
    return nullptr;
}

SupportFreeNode const* SupportNode::query_as_free_node() const {
    return nullptr;
}

SupportRailNode const* SupportNode::query_as_rail_node() const {
    return nullptr;
}

SupportBeamNode const* SupportNode::query_as_beam_node() const {
    return nullptr;
}

bool SupportNode::is_known_node() const {
    return query_as_free_node() != nullptr || query_as_footer_node() != nullptr || query_as_beam_node() != nullptr || query_as_rail_node() != nullptr;
}

Support* const* SupportNode::find_node_dependency(Support* const* first, Support* const* last) const {
    auto const* const rail_node = query_as_rail_node();
    if (rail_node == nullptr) {
        return std::find(first, last, this);
    }
    return std::find(first, last, rail_node->owner_rail_connector);
}

float SupportNode::node_distance(SupportNode* second, SupportBeamFrames* frames) const {
    auto const first_position = position(frames);
    auto const second_position = second->position(frames);
    auto const delta_x = first_position.x - second_position.x;
    auto const delta_y = first_position.y - second_position.y;
    auto const delta_z = first_position.z - second_position.z;
    auto const square_y = delta_y * delta_y;
    auto const square_xy = delta_x * delta_x + square_y;
    return std::sqrt(delta_z * delta_z + square_xy);
}
}
