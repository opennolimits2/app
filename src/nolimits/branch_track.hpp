#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/segment_section_part.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_end_extents.hpp"
#include "nolimits/track_handle.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace nolimits {
struct BranchTrack;
struct NLTrackTrigger;

struct BranchTrack : BaseTrack {
    BranchTrack(NLSpecialTrack const* owner, std::string const& name);
    ~BranchTrack() override;
    void matrix_at(TrackTrace trace_index, StepCoord coord, bool in_world_space, engine::Matrix4x3rm<double>& matrix) const override;
    StepCoord step_coord_from_vertex_span_position(double position) const override;
    double vertex_span_position_from_step_coord(StepCoord coord) const override;
    BranchTrack const* as_branch_track() const override;
    NLCoaster const* coaster() const override;
    BaseTrack* next_base_track() const override;
    BaseTrack* previous_base_track() const override;
    void placed_frame(engine::Matrix4x3rm<float>& frame) const override;
    void end_extents(TrackEndExtents* extents) const override;

    SegmentSectionPart segment_section;
    std::array<double, 4> end_slopes_and_shifts;
    engine::Matrix4x3rm<double> local_frame;
    NLSpecialTrack const* special_track = nullptr;
    engine::Matrix4x3rm<double> start_frame;
    engine::Matrix4x3rm<double> end_frame;
    std::array<double, 2> end_laterals;
    std::array<double, 4> end_radii;
    std::vector<engine::Vector3<double>> bezier_points;
    std::vector<BranchHostedObject> hosted_objects;
    std::unique_ptr<EditObject> frame_holder;
    float sky_light_factor = 1;
    std::int32_t previous_branch = -1;
    std::int32_t next_branch = -1;
    BranchLink previous_link = BranchLink::none;
    BranchLink next_link = BranchLink::none;

    SegmentSectionPart& segment_section_part() {
        return segment_section;
    }

    SegmentSectionPart const& segment_section_part() const {
        return segment_section;
    }

    void add_scene_object(engine::GameObject* object);
    void update_hosted_objects();
    void set_frame_holder(std::unique_ptr<EditObject> holder);
    void four_dimensional_parameter_and_sky_light_factor_at(double* four_dimensional_parameter, float* sky_light_factor, StepCoord coord) const;
    void compute_step_point_positions();
    void compute_parallel_transport();
    void build_roll();
    void build_traces(engine::Vector2<double> const& heartline_offset, engine::Vector2<double> const& third_trace_offset,
                      engine::Vector2<double> const& fourth_trace_offset);
    void set_bezier_points(engine::Vector3<double> const& up, std::int32_t count, engine::Vector3<double> const* points);
    engine::IntrusivePointer<NLTrackTrigger> create_trigger(double position);
    void remove_temporary_trigger(NLTrackTrigger const* trigger);
    void release_hosted_objects();
    void detach_hosted_objects();
    void build_sections(std::int64_t index);
};
}
