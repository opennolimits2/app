#pragma once

#include "engine/matrix.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/track_trace.hpp"

#include <cstdint>
#include <memory>

namespace engine {
struct Entity;
struct GameObject;
struct JobState;
}

namespace nolimits {
struct BaseTrack;
struct BranchTrack;
struct NLCoaster;
struct CustomTrack;
struct EditObject;
struct PathTable;
struct NLSpecialTrack;
struct TrackPoint;
struct CoasterStyle;
struct ProfileSweep;
struct TrackSegmentBuildContext;
struct SegmentExtentsQuadruple;
struct TrackEndConnection;
struct TrackEndExtents;
struct TrackLodSet;
struct TrackSegmentation;

struct Track {
    BaseTrack* base_track = nullptr;

    bool empty() const {
        return base_track == nullptr;
    }

    bool is_movable_branch() const;
    bool is_closed_circuit() const;
    StepCoord upper_step_coord() const;
    void remember_step_coord(StepCoord coord) const;
    StepCoord remembered_step_coord() const;
    std::int32_t step_point_count() const;
    double trace_distance(TrackTrace trace_index, StepCoord coord) const;
    double trace_length(TrackTrace trace_index) const;
    StepCoord step_coord_from_distance(TrackTrace trace_index, double distance) const;
    double shortest_trace_distance(TrackTrace trace_index, double from, double to) const;
    void frame_at(TrackTrace trace_index, StepCoord coord, bool world_space, engine::Matrix4x3rm<double>& frame) const;
    void frame_at_single_precision(TrackTrace trace_index, StepCoord coord, bool world_space, engine::Matrix4x3rm<float>& frame) const;
    void frame_at_distance(TrackTrace trace_index, double distance, bool world_space, engine::Matrix4x3rm<double>& frame) const;
    void step_attributes_at(StepCoord coord, double* four_dimensional_parameter, float* sky_light_factor) const;
    void step_attributes_at_distance(TrackTrace trace_index, double distance, double* four_dimensional_parameter,
                                     float* sky_light_factor) const;
    TrackSegmentation* segmentation() const;
    void end_extents(TrackEndExtents& extents) const;
    StepCoord step_coord_from_vertex_span_position(double position) const;
    NLCoaster const* coaster() const;
    BranchTrack const* branch_track() const;
    void assign_branch_frame_holder(std::unique_ptr<EditObject> holder) const;
    EditObject* branch_frame_holder() const;
    engine::Entity* pick_object() const;
    void detach_all_sections() const;
    CustomTrack const* custom_track() const;
    NLSpecialTrack const* special_track() const;
    std::int32_t branch_index() const;
    double vertex_span_position_from_step_coord(StepCoord coord) const;
    std::int32_t track_point_index(TrackPoint const* point) const;
    void remove_track_point(std::int32_t index) const;
    void add_track_point(TrackPoint* point) const;
    void single_precision_frame_at_distance(TrackTrace trace_index, double distance, bool world_space, engine::Matrix4x3rm<float>& frame) const;
    TrackEndConnection next_end_connection() const;
    TrackEndConnection previous_end_connection() const;
    void end_skews(double* start_skew, double* end_skew) const;
    void attach_lod_set(engine::JobState* job_state, PathTable* table, TrackLodSet* set) const;
    void host_object(engine::GameObject* object) const;
    double lateral_offset(NLCoaster const* coaster, CoasterStyle* style, double distance) const;
    ProfileSweep profile_sweep(TrackSegmentBuildContext const* context, double start_position, double end_position, double length, double width) const;
    double speed_at_position(double position) const;
    float sky_light_factor_at(TrackTrace trace_index, double distance) const;
    template <typename SwitchTrack>
    SwitchTrack const* shifting_switch_track() const;
    SegmentExtentsQuadruple segment_extents_quadruple(double length, double start_distance, double end_distance, double step) const;
    engine::Vector3<float> position_on_trace(StepCoord start, double offset) const;
    bool is_switch_or_transfer() const;
    bool is_switch_track() const;
    engine::Vector2<double> lateral_acceleration_at(CustomTrack const* custom_track, engine::Matrix4x3rm<double>* frame, StepCoord coord) const;
    double maximum_frame_rotation(std::int32_t segment_total, double track_length, double range_length, double from, double to) const;
    std::int32_t point_count_for_rotation(std::int32_t estimate, double track_length, double piece_length, double piece_start, double piece_end) const;
    void structure_frame(bool rotated, engine::Matrix4x3rm<float>& frame, engine::Matrix4x3rm<float>* raw_frame, double distance) const;
    void detect_vertical_tunnel_course(TrackTrace trace_index, double length, double start, double end, bool* vertical) const;
    void apply_tunnel_sky_light(bool fully_enclosed, double tunnel_length, double offset, double run_length, double start_coord, double end_coord,
                                float start_area, float end_area) const;
};
}
