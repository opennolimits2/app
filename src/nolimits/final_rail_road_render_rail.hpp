#pragma once

#include "engine/render_list_node.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/wear_type.hpp"

#include <cstdint>

namespace nolimits {
struct FinalRailRoadRenderRail : NLFinalRenderElement {
    void build(void* first_source, void* second_source, Track const* track, bool local_space, std::int32_t count,
               std::int32_t ring_count, WearType wear_type, double length, double start_position, double end_position,
               double first_offset, double second_offset, double width, double scale, TubeFlag const* flags, std::int32_t level,
               bool apply_instancing_flags);
};
}
