#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/segment_section_part.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/step_point.hpp"
#include "nolimits/trace.hpp"
#include "nolimits/track_end_extents.hpp"
#include "nolimits/track_handle.hpp"
#include "nolimits/track_segmentation.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <set>
#include <vector>

namespace nolimits {
struct CustomTrack;
struct BranchTrack;
struct NL4DParameterPoint;
struct TrackTriggerPoint;

struct BaseTrack : engine::RefObject {
    struct TempTrackTrigger;

    BaseTrack();
    ~BaseTrack() override;
    virtual void matrix_at(TrackTrace trace_index, StepCoord coord, bool in_world_space, engine::Matrix4x3rm<double>& matrix) const = 0;
    virtual StepCoord step_coord_from_vertex_span_position(double position) const = 0;
    virtual double vertex_span_position_from_step_coord(StepCoord coord) const = 0;
    virtual CustomTrack const* as_custom_track() const;
    virtual BranchTrack const* as_branch_track() const;
    virtual NLCoaster const* coaster() const = 0;
    virtual BaseTrack* next_base_track() const = 0;
    virtual BaseTrack* previous_base_track() const = 0;
    virtual void placed_frame(engine::Matrix4x3rm<float>& frame) const;
    virtual void end_extents(TrackEndExtents* extents) const;

    bool movable_branch = false;
    bool closed_circuit = false;
    std::set<NLSection const*> visited_stop_sections;
    std::vector<StepPoint> step_points;
    std::array<Trace, 4> traces;
    TrackSegmentation segmentation;
    std::vector<engine::IntrusivePointer<TrackPoint>> track_points;
    std::unique_ptr<std::vector<engine::IntrusivePointer<TempTrackTrigger>>> temporary_triggers;
    double remembered_step_coord = 0;

    Trace const& trace(TrackTrace which) const {
        return traces[static_cast<std::size_t>(which)];
    }

    void add_track_point(TrackPoint* point);
    void remove_track_point(std::int32_t index);
    void insert_track_point(std::int32_t index, TrackPoint* point);
    bool has_nearby_track_point(TrackPoint* point);
    bool nearest_step_coord(TrackTrace trace_index, bool from_distance, engine::Vector3<double> const* point, double* step_coord,
                            double distance) const;

    StepCoord upper_step_coord() const {
        auto count = static_cast<std::int32_t>(step_points.size());
        if (count == 0) {
            return {};
        }
        return {.value = static_cast<double>(std::max(count - 1, 0))};
    }

    double trace_distance(TrackTrace trace_index, StepCoord coord) const;
    double trace_length(TrackTrace trace_index) const;
    StepCoord step_coord_from_distance(TrackTrace trace_index, double distance, std::int32_t* step_index, double* step_fraction) const;
    double shortest_trace_distance(TrackTrace trace_index, double from, double to) const;
    double total_arc_length() const;
    StepCoord step_coord_from_arc_length(double arc_length) const;
    void compute_cumulative_arc_length();
    double speed_at(StepCoord coord) const;
    double ride_time_at(StepCoord coord) const;
    bool propagate_step_point_speeds(double entry_speed, bool already_started);
    bool propagate_step_point_speeds_from_rest();
    bool propagate_continued_step_point_speeds();
    void reset_step_point_ride_times();
    bool propagate_step_point_ride_times();
    void single_precision_frame_at(TrackTrace trace_index, bool world_space, engine::Matrix4x3rm<float>* frame, StepCoord coord) const;
    TrackPoint* track_point(std::int32_t index) const;
    std::int32_t track_point_index(TrackPoint const* point) const;
    std::int32_t track_trigger_point_count() const;
    TrackTriggerPoint* track_trigger_point(std::int32_t index) const;
    std::int32_t track_trigger_point_index(TrackTriggerPoint const* point) const;
    NL4DParameterPoint* four_dimensional_parameter_point(std::int32_t index) const;
    std::int32_t four_dimensional_parameter_point_index(NL4DParameterPoint const* point) const;
    bool owner_blocks_refinement();
    double side_angle(StepCoord coord, double lateral_offset, engine::Matrix4x3rm<double> const& frame_at_coord) const;
    void rail_segment_frames(double const* step_coord, engine::Matrix4x3rm<double>* frame, engine::Matrix4x3rm<double>* first,
                             engine::Matrix4x3rm<double>* second, engine::Matrix4x3rm<double>* third, engine::Matrix4x3rm<double>* fourth,
                             engine::Matrix4x3rm<double>* fifth);
    void load_branch_frame(StepCoord coord, engine::Matrix4x3rm<float>& frame) const;
    template <typename PointKind>
    bool conflicts_with_other_point_of_kind(Trace const& trace, TrackPoint const* point, double total_length, double distance, bool closed,
                                            PointKind (TrackPoint::*point_kind)(), double clearance);
    double chord_heading(StepCoord const& coord, double lateral_offset) const;

private:
    template <typename Cast>
    static auto nth_cast(std::vector<engine::IntrusivePointer<TrackPoint>> const& track_points, std::int32_t wanted, Cast cast);
    template <typename Cast, typename Point>
    static std::int32_t cast_index(std::vector<engine::IntrusivePointer<TrackPoint>> const& track_points, Point const* point, Cast cast);
};
}
