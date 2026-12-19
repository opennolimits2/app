#pragma once

#include "engine/render_list_node.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/final_render_element.hpp"

#include <cstdint>

namespace nolimits {
struct FinalCBeamBoxSpine : FinalBoxSpine {
    void build(void* first_source, void* second_source, Track const* track, std::int32_t count, std::int32_t step_count,
               TrackSegmentBuildContext const* context, BoxSpineSettings const* settings, double length, double start_position,
               double end_position, double texture_length, float width, float height, float wall_thickness, float lateral_offset, float vertical_offset,
               bool mirrored, std::int32_t level);
};
}
