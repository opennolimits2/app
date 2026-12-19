#include "nolimits/track_handle.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/entity.hpp"
#include "engine/file_path.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/moving_object.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/vector.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/curvature.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/editor_track_panels.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park.hpp"
#include "nolimits/section.hpp"
#include "nolimits/segment_mesh.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_pick_object.hpp"
#include "nolimits/step_point.hpp"
#include "nolimits/structure_frame.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_end_connection.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_pick_object.hpp"
#include "nolimits/track_profile_sweep.hpp"
#include "nolimits/track_sample_visitors.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_sky_light.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/track_tools.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_tunnel.hpp"
#include "nolimits/transfer_table_special_track.hpp"
#include "nolimits/unit_system.hpp"
#include "nolimits/various_types.hpp"
#include "nolimits/wood_magic.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {
double Track::maximum_frame_rotation(std::int32_t segment_total, double track_length, double range_length, double from, double to) const {
    constexpr engine::Vector3<double> UP_AXIS = {.x = 0, .y = 1, .z = 0};
    constexpr engine::Vector3<double> FORWARD_AXIS = {.x = 0, .y = 0, .z = -1};
    engine::Matrix4x3rm<double> frame;
    frame_at_distance(TrackTrace::center, from, false, frame);
    auto previous_up = frame.rotate_vector(UP_AXIS);
    auto previous_forward = frame.rotate_vector(FORWARD_AXIS);
    auto maximum = 0.0;
    if (segment_total < 1) {
        return maximum;
    }
    auto index = 0;
    do {
        ++index;
        auto const position = segment_boundary_position(index, segment_total, track_length, range_length, from, to);
        frame_at_distance(TrackTrace::center, position, false, frame);
        auto const current_up = frame.rotate_vector(UP_AXIS);
        auto const up_angle = engine::angle_between(previous_up, current_up, true);
        maximum = up_angle > maximum ? up_angle : maximum;
        previous_up = current_up;
        auto const current_forward = frame.rotate_vector(FORWARD_AXIS);
        auto const forward_angle = engine::angle_between(previous_forward, current_forward, true);
        maximum = forward_angle > maximum ? forward_angle : maximum;
        previous_forward = current_forward;
    } while (index != segment_total);
    return maximum;
}

engine::Vector2<double> Track::lateral_acceleration_at(CustomTrack const* custom_track, engine::Matrix4x3rm<double>* frame, StepCoord coord) const {
    auto const* const base = custom_track;
    auto const distance = base->trace_distance(TrackTrace::heartline, coord);
    engine::Matrix4x3rm<double> before;
    engine::Matrix4x3rm<double> after;
    base->matrix_at(TrackTrace::heartline, base->step_coord_from_distance(TrackTrace::heartline, distance + -0.5, nullptr, nullptr), true, before);
    base->matrix_at(TrackTrace::heartline, coord, true, *frame);
    base->matrix_at(TrackTrace::heartline, base->step_coord_from_distance(TrackTrace::heartline, distance + 0.5, nullptr, nullptr), true, after);
    auto speed = 0.0;
    if (base_track != nullptr) {
        speed = base_track->speed_at(coord);
    }
    auto const curvature = curvature_between(before, after, 1.0);
    return curvature_acceleration(curvature, *frame, engine::propagating_maximum(speed, 0.0));
}

bool Track::is_switch_or_transfer() const {
    auto const* const special = special_track();
    if (special == nullptr) {
        return false;
    }
    if (special->as_switch_track() != nullptr) {
        return true;
    }
    if (special->as_transfer_table_special_track() == nullptr) {
        return false;
    }
    return special->as_transfer_table_special_track()->transfer_mode == SpecialTrackType::transfer_table;
}

bool Track::is_switch_track() const {
    if (special_track() == nullptr) {
        return false;
    }
    return special_track()->as_switch_track() != nullptr;
}

engine::Vector3<float> Track::position_on_trace(StepCoord start, double offset) const {
    auto const start_distance = trace_distance(TrackTrace::center, start);
    auto const center_length = trace_length(TrackTrace::center);
    auto const distance = advance_track_position(is_closed_circuit(), false, center_length, start_distance, offset);
    engine::Matrix4x3rm<double> frame;
    frame_at_distance(TrackTrace::center, distance, true, frame);
    return {.x = static_cast<float>(frame.rows[0][3]), .y = static_cast<float>(frame.rows[1][3]), .z = static_cast<float>(frame.rows[2][3])};
}

SegmentExtentsQuadruple Track::segment_extents_quadruple(double length, double start_distance, double end_distance, double step) const {
    auto track_length = 0.0;
    if (base_track != nullptr) {
        track_length = base_track->trace_length(TrackTrace::center);
    }
    auto const count = segment_count(SegmentRounding::nearest, length, step);
    SegmentExtentsQuadruple result;
    if (count <= 0) {
        return result;
    }
    auto const spacing = length / static_cast<double>(count);
    auto const first_position = segment_boundary_position(0, count, track_length, length, start_distance, end_distance);
    engine::Matrix4x3rm<double> first_frame;
    frame_at_distance(TrackTrace::center, first_position, false, first_frame);
    auto minimum_x = 0.0;
    auto minimum_y = 0.0;
    auto last_x = 0.0;
    auto last_y = 0.0;
    std::int32_t index = 0;
    do {
        ++index;
        auto const position = segment_boundary_position(index, count, track_length, length, start_distance, end_distance);
        engine::Matrix4x3rm<double> frame;
        frame_at_distance(TrackTrace::center, position, false, frame);
        auto const curvature = curvature_between(first_frame, frame, spacing);
        last_x = curvature.x;
        last_y = curvature.y;
        minimum_x = last_x < minimum_x ? last_x : minimum_x;
        minimum_y = last_y < minimum_y ? last_y : minimum_y;
    } while (index != count);
    result.first = minimum_x;
    result.second = minimum_y;
    result.third = minimum_x < last_x ? last_x : minimum_x;
    result.fourth = minimum_y < last_y ? last_y : minimum_y;
    return result;
}

void Track::single_precision_frame_at_distance(TrackTrace trace_index, double distance, bool world_space, engine::Matrix4x3rm<float>& frame) const {
    engine::Matrix4x3rm<double> double_frame;
    frame_at_distance(trace_index, distance, world_space, double_frame);
    engine::convert<float, double>(double_frame, frame);
}

bool Track::is_movable_branch() const {
    return base_track != nullptr && base_track->movable_branch;
}

bool Track::is_closed_circuit() const {
    return base_track != nullptr && base_track->closed_circuit;
}

StepCoord Track::upper_step_coord() const {
    if (base_track == nullptr) {
        return {};
    }
    return base_track->upper_step_coord();
}

void Track::remember_step_coord(StepCoord coord) const {
    if (base_track != nullptr) {
        base_track->remembered_step_coord = coord.value;
    }
}

StepCoord Track::remembered_step_coord() const {
    if (base_track == nullptr) {
        return {};
    }
    auto const remembered = base_track->remembered_step_coord;
    auto const upper = base_track->upper_step_coord().value;
    return {.value = remembered > upper ? upper : remembered};
}

std::int32_t Track::step_point_count() const {
    if (base_track == nullptr) {
        return 0;
    }
    return static_cast<std::int32_t>(base_track->step_points.size());
}

double Track::trace_distance(TrackTrace trace_index, StepCoord coord) const {
    if (base_track == nullptr) {
        return 0;
    }
    return base_track->trace_distance(trace_index, coord);
}

double Track::trace_length(TrackTrace trace_index) const {
    if (base_track == nullptr) {
        return 0;
    }
    return base_track->trace_length(trace_index);
}

StepCoord Track::step_coord_from_distance(TrackTrace trace_index, double distance) const {
    if (base_track == nullptr) {
        return {};
    }
    return base_track->step_coord_from_distance(trace_index, distance, nullptr, nullptr);
}

double Track::shortest_trace_distance(TrackTrace trace_index, double from, double to) const {
    if (base_track == nullptr) {
        return 0;
    }
    return base_track->shortest_trace_distance(trace_index, from, to);
}

void Track::end_extents(TrackEndExtents& extents) const {
    if (base_track == nullptr) {
        extents = {};
        return;
    }
    base_track->end_extents(&extents);
}

TrackSegmentation* Track::segmentation() const {
    if (base_track != nullptr) {
        return &base_track->segmentation;
    }
    static TrackSegmentation empty_segmentation;
    return &empty_segmentation;
}

void Track::detach_all_sections() const {
    for (auto* const section : segmentation()->sections) {
        section->release_device_scene_objects();
    }
    if (base_track == nullptr) {
        return;
    }
    auto const* const custom = custom_track();
    auto const* const owner_branch = branch_track();
    if (owner_branch != nullptr) {
        auto const* const owner_special_track = owner_branch->special_track;
        if (owner_special_track != nullptr) {
            auto const* const indexed_branch = branch_track();
            ASSERT(indexed_branch != nullptr);
            auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(owner_special_track->branch_index(indexed_branch)));
            auto const& branch_tracks = owner_special_track->branch_tracks;
            ASSERT_VECTOR_INDEX(index, branch_tracks.size());
            branch_tracks[index]->detach_hosted_objects();
            return;
        }
    }
    if (custom != nullptr) {
        (const_cast<CustomTrack*>(custom))->release_pick_objects();
    }
}

StepCoord Track::step_coord_from_vertex_span_position(double position) const {
    if (base_track == nullptr) {
        return {};
    }
    return base_track->step_coord_from_vertex_span_position(position);
}

double Track::vertex_span_position_from_step_coord(StepCoord coord) const {
    if (base_track == nullptr) {
        return 0.0;
    }
    return base_track->vertex_span_position_from_step_coord(coord);
}

std::int32_t Track::track_point_index(TrackPoint const* point) const {
    if (base_track == nullptr) {
        return -1;
    }
    return base_track->track_point_index(point);
}

void Track::remove_track_point(std::int32_t index) const {
    if (base_track == nullptr) {
        return;
    }
    base_track->remove_track_point(index);
}

void Track::add_track_point(TrackPoint* point) const {
    if (base_track == nullptr) {
        return;
    }
    base_track->add_track_point(point);
}

CustomTrack const* Track::custom_track() const {
    if (base_track == nullptr) {
        return nullptr;
    }
    return base_track->as_custom_track();
}

NLSpecialTrack const* Track::special_track() const {
    if (base_track == nullptr) {
        return nullptr;
    }
    auto const* const branch_track = base_track->as_branch_track();
    if (branch_track == nullptr) {
        return nullptr;
    }
    return branch_track->special_track;
}

std::int32_t Track::branch_index() const {
    if (base_track == nullptr) {
        return -1;
    }
    auto const* const branch_track = base_track->as_branch_track();
    if (branch_track == nullptr) {
        return -1;
    }
    return branch_track->special_track->branch_index(branch_track);
}

NLCoaster const* Track::coaster() const {
    if (base_track == nullptr) {
        return nullptr;
    }
    return base_track->coaster();
}

BranchTrack const* Track::branch_track() const {
    if (base_track == nullptr) {
        return nullptr;
    }
    return base_track->as_branch_track();
}

void Track::step_attributes_at_distance(TrackTrace trace_index, double distance, double* four_dimensional_parameter,
                                          float* sky_light_factor) const {
    auto assign_defaults = [&] {
        if (four_dimensional_parameter != nullptr) {
            *four_dimensional_parameter = 0;
        }
        if (sky_light_factor != nullptr) {
            *sky_light_factor = 1;
        }
    };
    if (base_track == nullptr) {
        return assign_defaults();
    }
    auto const* const custom = base_track->as_custom_track();
    if (custom != nullptr) {
        auto const coord = custom->step_coord_from_distance(trace_index, distance, nullptr, nullptr);
        return custom->four_dimensional_parameter_and_sky_light_factor_at(four_dimensional_parameter, sky_light_factor, coord);
    }
    auto const* const first_branch = base_track->as_branch_track();
    if (first_branch == nullptr) {
        return assign_defaults();
    }
    auto const* const special = first_branch->special_track;
    if (special == nullptr) {
        return assign_defaults();
    }
    auto const* const second_branch = base_track->as_branch_track();
    auto const index = second_branch != nullptr ? second_branch->special_track->branch_index(second_branch) : -1;
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    auto const size = special->branch_tracks.size();
    ASSERT_VECTOR_INDEX(position, size);
    auto const* const branch = special->branch_tracks[position].get();
    auto const coord = branch->step_coord_from_distance(trace_index, distance, nullptr, nullptr);
    branch->four_dimensional_parameter_and_sky_light_factor_at(four_dimensional_parameter, sky_light_factor, coord);
}

void Track::step_attributes_at(StepCoord coord, double* four_dimensional_parameter, float* sky_light_factor) const {
    auto assign_defaults = [&] {
        if (four_dimensional_parameter != nullptr) {
            *four_dimensional_parameter = 0;
        }
        if (sky_light_factor != nullptr) {
            *sky_light_factor = 1;
        }
    };
    if (base_track == nullptr) {
        return assign_defaults();
    }
    auto const* const custom = base_track->as_custom_track();
    if (custom != nullptr) {
        return custom->four_dimensional_parameter_and_sky_light_factor_at(four_dimensional_parameter, sky_light_factor, coord);
    }
    if (base_track == nullptr) {
        return assign_defaults();
    }
    auto const* const first_branch = base_track->as_branch_track();
    if (first_branch == nullptr) {
        return assign_defaults();
    }
    auto const* const special = first_branch->special_track;
    if (special == nullptr) {
        return assign_defaults();
    }
    auto const size = special->branch_tracks.size();
    ASSERT(base_track != nullptr);
    auto const* const second_branch = base_track->as_branch_track();
    ASSERT(second_branch != nullptr);
    auto const index = second_branch->special_track->branch_index(second_branch);
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, size);
    auto const* const branch = special->branch_tracks[position].get();
    branch->four_dimensional_parameter_and_sky_light_factor_at(four_dimensional_parameter, sky_light_factor, coord);
}

void Track::frame_at(TrackTrace trace_index, StepCoord coord, bool world_space, engine::Matrix4x3rm<double>& frame) const {
    if (base_track == nullptr) {
        frame = engine::Matrix4x3rm<double>::identity();
        return;
    }
    base_track->matrix_at(trace_index, coord, world_space, frame);
}

void Track::frame_at_single_precision(TrackTrace trace_index, StepCoord coord, bool world_space, engine::Matrix4x3rm<float>& frame) const {
    engine::Matrix4x3rm<double> double_frame;
    if (base_track == nullptr) {
        double_frame = engine::Matrix4x3rm<double>::identity();
    } else {
        base_track->matrix_at(trace_index, coord, world_space, double_frame);
    }
    engine::convert<float, double>(double_frame, frame);
}

void Track::frame_at_distance(TrackTrace trace_index, double distance, bool world_space, engine::Matrix4x3rm<double>& frame) const {
    if (base_track == nullptr) {
        frame = engine::Matrix4x3rm<double>::identity();
        return;
    }
    auto const coord = base_track->step_coord_from_distance(trace_index, distance, nullptr, nullptr);
    base_track->matrix_at(trace_index, coord, world_space, frame);
    auto remaining = distance;
    auto const* const current = base_track;
    if (current == nullptr) {
        if (!(remaining < 0.0)) {
            remaining = remaining - 0.0;
            if (!(remaining > 0.0)) {
                return;
            }
        }
    } else {
        if (current->closed_circuit) {
            return;
        }
        if (!(remaining < 0.0)) {
            remaining = remaining - current->trace_length(trace_index);
            if (!(remaining > 0.0)) {
                return;
            }
        }
    }
    if (remaining == 0.0) {
        return;
    }
    frame.translate_locally(0.0, 0.0, -remaining);
}

TrackEndConnection Track::next_end_connection() const {
    if (base_track == nullptr) {
        return {};
    }
    auto const* const custom_track = this->custom_track();
    auto const* const branch = branch_track();
    auto const* const special_track = branch != nullptr ? branch->special_track : nullptr;
    if (custom_track != nullptr) {
        if (custom_track->next_special_track == nullptr) {
            return {};
        }
        return {.special_track = custom_track->next_special_track, .custom_next_connection_index = custom_track->next_connection_index};
    }
    if (special_track == nullptr) {
        return {};
    }
    void const* connected = nullptr;
    std::int32_t connection_index = -1;
    if (!special_track->next_connection_target(branch_index(), &connected, &connection_index)) {
        return {};
    }
    if (connected == nullptr) {
        return {.special_track = special_track, .next_branch_index = connection_index};
    }
    return {.special_track = nullptr, .connected_track = connected};
}

TrackEndConnection Track::previous_end_connection() const {
    if (base_track == nullptr) {
        return {};
    }
    auto const* const custom_track = this->custom_track();
    auto const* const branch = branch_track();
    auto const* const special_track = branch != nullptr ? branch->special_track : nullptr;
    if (custom_track != nullptr) {
        if (custom_track->previous_special_track == nullptr) {
            return {};
        }
        return {.special_track = custom_track->previous_special_track, .custom_previous_connection_index = custom_track->previous_connection_index};
    }
    if (special_track == nullptr) {
        return {};
    }
    void const* connected = nullptr;
    std::int32_t connection_index = -1;
    if (!special_track->previous_connection_target(branch_index(), &connected, &connection_index)) {
        return {};
    }
    if (connected == nullptr) {
        return {.special_track = special_track, .previous_branch_index = connection_index};
    }
    return {.special_track = nullptr, .connected_track = connected};
}

void Track::attach_lod_set(engine::JobState* job_state, PathTable* table, TrackLodSet* set) const {
    auto* const shared = set->shared_object();
    if (shared == nullptr) {
        return;
    }
    static_cast<FinalRenderSegment*>(shared)->attach_lod_set(job_state, table, set);
    host_object(static_cast<engine::GameObject*>(shared));
}

double Track::lateral_offset(NLCoaster const* coaster, CoasterStyle* style, double distance) const {
    double parameter = 0;
    step_attributes_at_distance(TrackTrace::center, distance, &parameter, nullptr);
    return style->mapped_four_dimensional_parameter(parameter, coaster->four_dimensional_center);
}

void Track::assign_branch_frame_holder(std::unique_ptr<EditObject> holder) const {
    if (base_track == nullptr) {
        return;
    }
    auto const* const branch = base_track->as_branch_track();
    if (branch == nullptr) {
        return;
    }
    auto const* const special_track = branch->special_track;
    if (special_track == nullptr) {
        return;
    }
    ASSERT(base_track != nullptr);
    auto const* const hosted_branch = base_track->as_branch_track();
    ASSERT(hosted_branch != nullptr);
    auto const index = hosted_branch->special_track->branch_index(hosted_branch);
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    auto const size = special_track->branch_tracks.size();
    ASSERT_VECTOR_INDEX(position, size);
    auto* const target = special_track->branch_tracks[position].get();
    target->set_frame_holder(std::move(holder));
}

EditObject* Track::branch_frame_holder() const {
    if (base_track == nullptr) {
        return nullptr;
    }
    auto const* const branch = base_track->as_branch_track();
    if (branch == nullptr) {
        return nullptr;
    }
    auto const* const special_track = branch->special_track;
    if (special_track == nullptr) {
        return nullptr;
    }
    auto const* const hosted_branch = base_track->as_branch_track();
    ASSERT(hosted_branch != nullptr);
    auto const index = hosted_branch->special_track->branch_index(hosted_branch);
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    auto const size = special_track->branch_tracks.size();
    ASSERT_VECTOR_INDEX(position, size);
    return special_track->branch_tracks[position]->frame_holder.get();
}

engine::Entity* Track::pick_object() const {
    if (base_track == nullptr) {
        return nullptr;
    }
    auto const* const custom = base_track->as_custom_track();
    if (custom != nullptr) {
        return static_cast<engine::Entity*>(custom->pick_object.get());
    }
    auto const* const branch = base_track->as_branch_track();
    if (branch == nullptr) {
        return nullptr;
    }
    auto const* const special_track = branch->special_track;
    if (special_track == nullptr) {
        return nullptr;
    }
    return static_cast<engine::Entity*>(special_track->pick_object.get());
}

void Track::host_object(engine::GameObject* object) const {
    if (base_track == nullptr) {
        return;
    }
    auto* const custom_track = const_cast<CustomTrack*>(this->custom_track());
    if (base_track != nullptr) {
        auto const* const branch_track = this->branch_track();
        if (branch_track != nullptr) {
            auto const* const special_track = branch_track->special_track;
            if (special_track != nullptr) {
                auto const size = special_track->branch_tracks.size();
                ASSERT(base_track != nullptr);
                auto const* const hosted_branch = this->branch_track();
                ASSERT(hosted_branch != nullptr);
                auto const index = hosted_branch->special_track->branch_index(hosted_branch);
                auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
                ASSERT_VECTOR_INDEX(position, size);
                special_track->branch_tracks[position]->add_scene_object(object);
                return;
            }
        }
    }
    if (custom_track != nullptr) {
        custom_track->add_scene_object(object);
    }
}

ProfileSweep Track::profile_sweep(TrackSegmentBuildContext const* context, double start_position, double end_position, double length, double width) const {
    auto const& extents = context->end_extents;
    ProfileSweep sweep;
    sweep.start_position = start_position;
    sweep.end_position = end_position;
    sweep.length = length;
    auto first_slope = extents.first_slope;
    auto first_offset = 0.0;
    auto second_offset = 0.0;
    if (first_slope != 0.0) {
        first_offset = width * std::tan(first_slope) + 0.0;
    }
    auto second_slope = extents.second_slope;
    if (second_slope != 0.0) {
        second_offset = width * std::tan(second_slope) + 0.0;
    }
    auto const first_lateral = extents.first_lateral != 0.0 ? extents.first_lateral : -0.0;
    auto start_shift = first_offset + first_lateral;
    auto const second_lateral = extents.second_lateral == 0.0 ? 0.0 : extents.second_lateral;
    auto first_x = first_slope + extents.first_shift;
    auto second_x = second_slope + extents.second_shift;
    sweep.first_offset = first_x;
    sweep.second_offset = second_x;
    auto const first_radius = extents.first_radius;
    if (first_radius != 0.0) {
        auto const direction = first_radius < 0.0 ? -1.0 : 1.0;
        auto const radius_square = first_radius * first_radius;
        auto const width_square = width * width;
        auto const root = std::sqrt(radius_square - width_square);
        start_shift += extents.first_radius_offset - direction * root;
        sweep.first_offset = first_x + std::atan2(width, first_radius);
    }
    auto end_shift = second_offset - second_lateral;
    auto const second_radius = extents.second_radius;
    if (second_radius != 0.0) {
        auto const direction = second_radius < 0.0 ? -1.0 : 1.0;
        auto const radius_square = second_radius * second_radius;
        auto const width_square = width * width;
        auto const root = std::sqrt(radius_square - width_square);
        end_shift += direction * root + extents.second_radius_offset;
        sweep.second_offset = second_x - std::atan2(width, second_radius);
    }
    if (start_shift != 0.0) {
        sweep.length = length - start_shift;
        auto const track_length = trace_length(TrackTrace::center);
        sweep.start_position = advance_track_position(is_closed_circuit(), true, track_length, start_position, start_shift);
    }
    if (end_shift != 0.0) {
        sweep.length = end_shift + sweep.length;
        auto const track_length = trace_length(TrackTrace::center);
        sweep.end_position = advance_track_position(is_closed_circuit(), true, track_length, end_position, end_shift);
    }
    return sweep;
}

double Track::speed_at_position(double position) const {
    if (base_track == nullptr) {
        return 0.0;
    }
    auto const coord = step_coord_from_distance(TrackTrace::heartline, position);
    return base_track->speed_at(coord);
}

namespace {
constexpr auto MAXIMUM_ROTATION = 0x1.57254c2c98977p-6;
}

std::int32_t Track::point_count_for_rotation(std::int32_t estimate, double track_length, double piece_length, double piece_start, double piece_end) const {
    if (static_cast<std::uint32_t>(estimate) < 2) {
        return 1;
    }
    std::int32_t low = 1;
    std::int32_t high = estimate;
    std::int32_t middle = estimate;
    while (true) {
        auto const rotation = maximum_frame_rotation(middle, track_length, piece_length, piece_start, piece_end);
        if (rotation > MAXIMUM_ROTATION) {
            low = middle + 1;
            auto const gap = high - low;
            if (gap <= 0) {
                return high;
            }
            auto const candidate = low + gap / 2;
            if (candidate >= high) {
                return high;
            }
            middle = candidate;
            if (low >= high) {
                return candidate;
            }
            continue;
        }
        if (!(rotation < MAXIMUM_ROTATION)) {
            return middle;
        }
        auto const distance = middle - low;
        auto const half = distance / 2;
        auto const step = half > 1 ? half : 1;
        auto const lowered = middle - step;
        auto const candidate = lowered > low ? lowered : low;
        high = middle;
        middle = candidate;
        if (low >= high) {
            return candidate;
        }
    }
}

float Track::sky_light_factor_at(TrackTrace trace_index, double distance) const {
    auto factor = 1.0F;
    if (custom_track() != nullptr) {
        if (step_point_count() < 1) {
            return 1.0F;
        }
        auto const coord = step_coord_from_distance(trace_index, distance);
        step_attributes_at(coord, nullptr, &factor);
        return factor;
    }
    auto const* const branch = branch_track();
    if (branch == nullptr) {
        return 1.0F;
    }
    return branch->sky_light_factor;
}

void Track::detect_vertical_tunnel_course(TrackTrace trace_index, double length, double start, double end, bool* vertical) const {
    auto const probe = engine::Vector3<double>{.x = 0, .y = 0, .z = -4.0};
    auto const track_length = trace_length(trace_index);
    auto const count = segment_count(SegmentRounding::nearest, length, 0.1);
    *vertical = false;
    if (count < 0) {
        return;
    }
    for (std::int32_t index = 0; index != count + 1; ++index) {
        auto const position = segment_boundary_position(index, count, track_length, length, start, end);
        engine::Matrix4x3rm<double> frame;
        frame_at_distance(trace_index, position, true, frame);
        auto const rotated = frame.rotate_vector(probe);
        auto const x_squared = rotated.x * rotated.x;
        auto const horizontal = std::sqrt(rotated.z * rotated.z + x_squared);
        if (horizontal < 0.125) {
            *vertical = true;
            return;
        }
    }
}

void Track::structure_frame(bool rotated, engine::Matrix4x3rm<float>& frame, engine::Matrix4x3rm<float>* raw_frame, double distance) const {
    auto const flagged = base_track != nullptr && base_track->movable_branch;
    single_precision_frame_at_distance(TrackTrace::center, distance, !flagged, frame);
    if (raw_frame != nullptr) {
        *raw_frame = frame;
    }
    if (rotated) {
        frame.rotate_locally_around_z(-engine::radians(90.0f));
    }
    auto const forward_x = frame.rows[0][2];
    auto const forward_z = frame.rows[2][2];
    auto const pitch = std::atan2(-frame.rows[1][2], std::sqrt(forward_x * forward_x + forward_z * forward_z));
    if (!(std::fabs(pitch) < engine::radians(45.0f))) {
        return;
    }
    if (frame.rows[1][1] < 0) {
        return;
    }
    engine::Matrix4x3rm<double> precise;
    engine::convert(frame, precise);
    if (!(std::fabs(static_cast<float>(horizontal_roll_angle(precise))) < 1.553343f)) {
        return;
    }
    remove_frame_roll(frame);
}
}
