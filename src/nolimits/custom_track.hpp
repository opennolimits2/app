#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/segment_section_part.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/track_handle.hpp"
#include "nolimits/track_interval.hpp"

#include <cstdint>
#include <set>
#include <vector>

namespace nolimits {
struct CustomTrack;
struct RollPoint;
struct SupportTrackPoint;
struct CustomTrackPickObject;

struct CustomTrack : BaseTrack {
    explicit CustomTrack(NLCoaster* coaster);
    ~CustomTrack() override;
    void matrix_at(TrackTrace trace_index, StepCoord coord, bool in_world_space, engine::Matrix4x3rm<double>& matrix) const override;
    StepCoord step_coord_from_vertex_span_position(double position) const override;
    double vertex_span_position_from_step_coord(StepCoord coord) const override;
    CustomTrack const* as_custom_track() const override;
    NLCoaster const* coaster() const override;
    BaseTrack* next_base_track() const override;
    BaseTrack* previous_base_track() const override;

    NLCoaster const* owner_coaster = nullptr;
    engine::IntrusivePointer<CustomTrackPickObject> pick_object;
    std::vector<engine::IntrusivePointer<engine::GameObject>> hosted_objects;
    std::vector<engine::IntrusivePointer<NLVertex>> vertices;
    std::vector<TrackPoint*> sorted_track_points;
    std::vector<TrackInterval> intervals;
    engine::IntrusivePointer<RollPoint> start_roll_point;
    engine::IntrusivePointer<RollPoint> end_roll_point;
    NLSpecialTrack const* next_special_track = nullptr;
    std::int32_t next_connection_index = -1;
    NLSpecialTrack const* previous_special_track = nullptr;
    std::int32_t previous_connection_index = -1;
    SegmentSectionPart segment_section;
    bool flagged_for_rebuild = false;

    SegmentSectionPart& segment_section_part() {
        return segment_section;
    }

    SegmentSectionPart const& segment_section_part() const {
        return segment_section;
    }

    void four_dimensional_parameter_and_sky_light_factor_at(double* four_dimensional_parameter, float* sky_light_factor,
                                                             StepCoord coord) const;
    double interval_coord_from_vertex_span_position(double position) const;
    double vertex_span_position_from_interval_coord(double interval_coord) const;
    NLVertex* vertex(std::int32_t index) const;
    void remove_vertex(std::int32_t index);
    void insert_vertex(std::int32_t index, NLVertex* inserted);
    std::int32_t vertex_index(NLVertex const* vertex) const;
    void add_scene_object(engine::GameObject* object);
    std::int32_t roll_point_count(bool include_start, bool include_end) const;
    RollPoint* roll_point(std::int32_t index, bool include_start, bool include_end) const;
    std::int32_t roll_point_index(RollPoint const* point, bool include_start, bool include_end) const;
    std::int32_t support_track_point_count() const;
    SupportTrackPoint* support_track_point(std::int32_t index) const;
    void append_linear_interval(std::int32_t from, std::int32_t to);
    void append_curved_intervals(std::int32_t from, std::int32_t to);
    void append_run_intervals(std::int32_t start, std::int32_t walk_count);
    void build_intervals();
    void compute_step_point_positions();
    void compute_parallel_transport();
    void build_roll();
    void build_four_dimensional_parameters();
    void build_sections();
    bool has_free_strict_vertex() const;
    bool is_free_vertex(std::int32_t index) const;
    std::int32_t wrapped_vertex_index(std::int32_t offset) const;
    void detach_sections();
    void build_traces(bool build_second_trace, bool build_third_trace, bool build_fourth_trace, engine::Vector2<double> const& heartline_offset,
                      engine::Vector2<double> const& third_trace_offset, engine::Vector2<double> const& fourth_trace_offset);
    void set_next_special_track(NLSpecialTrack* special_track, std::int32_t connection);
    void set_previous_special_track(NLSpecialTrack* special_track, std::int32_t connection);
    void add_vertex(std::int32_t index, engine::Vector3<double> const& position, bool strict, double weight);
    bool selected_vertex_range(std::int32_t* first_selected, std::int32_t* last_selected) const;
    void release_pick_objects();
    void close(bool closed);

private:
    template <typename Cast>
    static std::int32_t checked_count(std::vector<engine::IntrusivePointer<TrackPoint>> const& track_points, Cast cast);
};
}
