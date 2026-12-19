#pragma once

#include "engine/render_list_node.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/final_render_element.hpp"

#include <cstdint>

namespace nolimits {
struct FinalRailRoadBedSpine : NLFinalRenderElement {
    void build(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const* context, std::int32_t level,
               bool local_space, TubeFlag const* flags, double length, double start_position, double end_position, double unused_scale,
               double bed_width, double scale, double base_height, double first_offset, std::int32_t count, std::int32_t ring_count,
               double second_offset);
};
}
