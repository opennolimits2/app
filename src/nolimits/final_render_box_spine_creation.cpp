#include "nolimits/final_band_m_box_spine.hpp"
#include "nolimits/final_c_beam_box_spine.hpp"
#include "nolimits/final_hard_box_spine.hpp"
#include "nolimits/final_render_element.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {

std::unique_ptr<NLFinalRenderElement> create_band_m_box_spine(void* first_source, void* second_source, Track const* track,
                                                  TrackSegmentBuildContext const* context, BoxSpineSettings const* settings,
                                                  std::uint32_t previous_kind, std::int32_t kind, std::uint8_t next_kind, double length,
                                                  double start_position, double end_position, double segment_spacing, std::int32_t level) {
    auto element = std::make_unique<FinalBandMBoxSpine>();
    auto settings_copy = *settings;
    element->build(first_source, second_source, track, context, &settings_copy, previous_kind, kind, length, start_position, end_position,
                   segment_spacing, next_kind, level);
    return element;
}

std::unique_ptr<NLFinalRenderElement> create_box_spine(void* first_source, void* second_source, Track const* track, std::int32_t ring_mode,
                                           TrackSegmentBuildContext const* context, BoxSpineSettings const* settings, std::int32_t level,
                                           double length, double start_position, double end_position, double segment_spacing, double width,
                                           double first_extent, double second_extent, double third_extent) {
    auto element = std::make_unique<FinalUniversalBoxSpine>();
    auto const settings_copy = *settings;
    element->build(first_source, second_source, track, ring_mode, context, &settings_copy, level, length, start_position, end_position, segment_spacing,
                   width, first_extent, second_extent, third_extent);
    return element;
}

std::unique_ptr<NLFinalRenderElement> create_c_beam_box_spine(void* first_source, void* second_source, Track const* track, std::int32_t count,
                                                  std::int32_t step_count, TrackSegmentBuildContext const* context,
                                                  BoxSpineSettings const* settings, bool mirrored, double length, double start_position, double end_position, double texture_length,
                                                  float width, float height, float wall_thickness, float lateral_offset, float vertical_offset,
                                                  std::int32_t level) {
    auto element = std::make_unique<FinalCBeamBoxSpine>();
    auto const settings_copy = *settings;
    element->build(first_source, second_source, track, count, step_count, context, &settings_copy, length, start_position, end_position, texture_length,
                   width, height, wall_thickness, lateral_offset, vertical_offset, mirrored, level);
    return element;
}

std::unique_ptr<NLFinalRenderElement> create_hard_box_spine(void* first_source, void* second_source, Track const* track, std::int32_t count,
                                                std::int32_t step_count, TrackSegmentBuildContext const* context,
                                                HardBoxSpineSettings const* settings, std::int32_t level, double length, double start_position,
                                                double end_position, double texture_length, double profile_length, float width, float height,
                                                float lateral_offset, float vertical_offset, RailSweepOutput* observer) {
    auto element = std::make_unique<FinalHardBoxSpine>();
    element->build(first_source, second_source, track, count, step_count, context, settings, length, start_position, end_position, texture_length,
                   profile_length, width, height, lateral_offset, vertical_offset, level, observer);
    return element;
}

}
