#pragma once

#include "nolimits/box_spine_settings.hpp"
#include "nolimits/final_render_element.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
struct FinalIBeamBoxSpine : FinalBoxSpine {
    void build(void* first_source, void* second_source, Track const* track, std::int32_t count, std::int32_t step_count,
               TrackSegmentBuildContext const* context, BoxSpineSettings const* settings, double length, double start_position,
               double end_position, double texture_length, float width, float height, float wall_thickness, float lateral_offset, float vertical_offset,
               std::int32_t level);

    static std::unique_ptr<NLFinalRenderElement> create(void* first_source, void* second_source, Track const* track, std::int32_t count,
                                                        std::int32_t step_count, TrackSegmentBuildContext const* context,
                                                        BoxSpineSettings const* settings, double length, double start_position, double end_position,
                                                        double texture_length, float width, float height, float wall_thickness, float lateral_offset,
                                                        float vertical_offset, std::int32_t level);
};
}
