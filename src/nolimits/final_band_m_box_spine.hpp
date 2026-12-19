#pragma once

#include "engine/render_list_node.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/final_render_element.hpp"

#include <cstdint>

namespace nolimits {
struct FinalBandMBoxSpine : FinalBoxSpine {
    void build(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const* context,
               BoxSpineSettings* settings, std::uint32_t previous_kind, std::int32_t kind, double length, double start_position,
               double end_position, double segment_spacing, std::uint8_t next_kind, std::int32_t level);
};
}
