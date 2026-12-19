#include "nolimits/supports.hpp"

#include "engine/allege.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/support_beam_nodes_pick_object.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_track_point.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::int32_t RAIL_NODE_COUNT = 6;
}

void SupportNodeIterator::visit_rail_nodes(SupportRailConnector* connector) const {
    for (std::int32_t index = 0; index != RAIL_NODE_COUNT; ++index) {
        visit(static_cast<SupportNode*>(connector->support_node(index, false)));
    }
}

void SupportNodeIterator::visit_pick_object_nodes(engine::RefObject* pick) const {
    auto* const pick_object = static_cast<SupportBeamNodesPickObject*>(pick);
    if (pick_object->beam == nullptr) {
        return;
    }
    auto const count = static_cast<std::int32_t>(pick_object->beam->beam_nodes.size());
    if (count < 1) {
        return;
    }
    for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        auto* const beam = pick_object->beam;
        if (beam == nullptr) {
            visit(static_cast<SupportNode*>(nullptr));
            continue;
        }
        auto const size = beam->beam_nodes.size();
        if (static_cast<std::int64_t>(index) >= static_cast<std::int64_t>(static_cast<std::int32_t>(size))) {
            visit(static_cast<SupportNode*>(nullptr));
            continue;
        }
        ASSERT_VECTOR_INDEX(index, size);
        visit(static_cast<SupportNode*>(beam->beam_nodes[index].get()));
    }
}

void SupportNodeIterator::visit_track_nodes(NLCoaster* coaster) const {
    auto const track_count = static_cast<std::uint32_t>(coaster->custom_tracks.size());
    if (static_cast<std::int32_t>(track_count) < 1) {
        return;
    }
    for (std::uint64_t track_position = 0; track_position != track_count; ++track_position) {
        auto const& tracks = coaster->custom_tracks;
        ASSERT_VECTOR_INDEX(track_position, tracks.size());
        auto* const track = tracks[track_position].get();
        auto const point_count = track->support_track_point_count();
        if (point_count < 1) {
            continue;
        }
        for (std::int32_t point_index = 0; point_index != point_count; ++point_index) {
            auto* const point = track->support_track_point(point_index);
            visit_rail_nodes(point->rail_connector.get());
        }
    }
}
}
