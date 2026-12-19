#pragma once

#include "engine/moving_mesh_object.hpp"
#include "engine/view_state.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/final_render_element.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {

struct JobState;

}

namespace nolimits {

struct PathTable;
struct Track;
struct TrackLodSet;
struct RailSweepOutput;
struct TrackSegmentBuildContext;

inline constexpr std::size_t FINAL_RENDER_SLOT_COUNT = 8;
inline constexpr std::size_t FINAL_RENDER_LEVEL_COUNT = 4;

struct FinalRenderSegment : engine::MovingMeshObject {
    explicit FinalRenderSegment(bool moving_object);
    ~FinalRenderSegment() override;
    std::int32_t select_level_of_detail(engine::ViewState const& view) const override;
    void render(engine::ViewState const* view, std::int32_t level_of_detail) override;

    std::int32_t slot_count = 0;
    std::array<std::array<std::unique_ptr<NLFinalRenderElement>, FINAL_RENDER_LEVEL_COUNT>, FINAL_RENDER_SLOT_COUNT> slots = {};

    void attach_lod_set(engine::JobState* job_state, PathTable* table, TrackLodSet* set);
    void add_beam_box_spines(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const* context,
                             BoxSpineSettings* settings, BeamSpineShape shape, double length, double start_position, double end_position,
                             double piece_length, double width, double height, double wall_thickness, double lateral_offset, double vertical_offset);
    void add_hard_box_spines(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const* context,
                             HardBoxSpineSettings const* settings, RailSweepOutput* observer, double length, double start_position,
                             double end_position, double piece_length, double width, double height, double lateral_offset,
                             double vertical_offset);
    void add_rail_road_bed_spines(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const* context,
                                  double length, double start_position, double end_position, double scale, double base_height);
    void add_rail_road_render_rails(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const* context,
                                    RailRoadRailSettings const* settings, bool mirrored, double length, double start_position,
                                    double end_position, double first_extra_offset, double second_extra_offset);
    void add_band_m_box_spines(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const* context,
                               BoxSpineSettings* settings, std::uint32_t previous_kind, std::int32_t kind, double length, double start_position,
                               double end_position, double segment_spacing, std::uint8_t next_kind);
    void add_box_spines(void* first_source, void* second_source, Track const* track, std::int32_t rings_per_repeat, TrackSegmentBuildContext const* context,
                        BoxSpineSettings* settings, double length, double start_position, double end_position, double segment_spacing, double width,
                        double first_extent, double second_extent, double third_extent);
    void add_cross_ties(engine::JobState* job_state, PathTable* render_style, Track const* track, void* unused_argument,
                        TrackSegmentBuildContext const* context, CrossTieFlag* flags_pointer, engine::BaseObject* options, double range_length,
                        double range_begin, double range_end, double segment_length, double margin);
    void count_slot();
    void place_if_present(std::size_t level, std::unique_ptr<NLFinalRenderElement> element);
    void place(std::size_t level, std::unique_ptr<NLFinalRenderElement> element);
};

}
