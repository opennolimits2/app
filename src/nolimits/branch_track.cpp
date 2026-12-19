#include "nolimits/branch_track.hpp"

#include "engine/allege.hpp"
#include "engine/entity.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/moving_object.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/section.hpp"
#include "nolimits/segment_section_part.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/step_point.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_tools.hpp"
#include "nolimits/track_trigger.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
StepCoord BranchTrack::step_coord_from_vertex_span_position(double position) const {
    if (position <= 0 || step_points.empty()) {
        return {};
    }
    auto count = step_points.size();
    if (position >= 1) {
        return {.value = static_cast<double>(static_cast<std::int32_t>(count) - 1)};
    }
    return {.value = static_cast<double>(count - 1) * position};
}

double BranchTrack::vertex_span_position_from_step_coord(StepCoord coord) const {
    if (step_points.empty() || coord.value <= 0) {
        return 0;
    }
    auto last_index = step_points.size() - 1;
    if (coord.value >= static_cast<double>(static_cast<std::int32_t>(last_index))) {
        return 1;
    }
    return coord.value / static_cast<double>(last_index);
}

void BranchTrack::matrix_at(TrackTrace trace_index, StepCoord coord, bool in_world_space, engine::Matrix4x3rm<double>& matrix) const {
    ASSERT(trace_index <= TrackTrace::station_spline);
    trace(trace_index).matrix_at(step_points, false, matrix, coord);
    if (!in_world_space) {
        return;
    }
    auto const local_matrix = matrix;
    matrix = special_track->frame;
    matrix *= local_frame;
    matrix *= local_matrix;
}

void BranchTrack::end_extents(TrackEndExtents* extents) const {
    *extents = {};
    extents->first_lateral = end_laterals[0];
    extents->second_lateral = end_laterals[1];
    extents->first_slope = end_slopes_and_shifts[0];
    extents->second_slope = end_slopes_and_shifts[1];
    extents->first_shift = end_slopes_and_shifts[2];
    extents->second_shift = end_slopes_and_shifts[3];
    extents->first_radius = end_radii[0];
    extents->first_radius_offset = end_radii[1];
    extents->second_radius = end_radii[2];
    extents->second_radius_offset = end_radii[3];
}

NLCoaster const* BranchTrack::coaster() const {
    if (special_track == nullptr) {
        return nullptr;
    }
    return special_track->owner_coaster;
}

BaseTrack* BranchTrack::next_base_track() const {
    auto const& branches = special_track->branch_tracks;
    auto const count = branches.size();
    auto found = count;
    for (std::size_t index = 0; index < count; ++index) {
        if (branches[index].get() == this) {
            found = index;
            break;
        }
    }
    ASSERT(found != count);
    ASSERT_VECTOR_INDEX(found, count);
    auto const& branch = *branches[found];
    if (branch.next_link == BranchLink::switched) {
        auto const switched = branch.next_branch;
        if (switched == -1) {
            return nullptr;
        }
        auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(switched));
        ASSERT_VECTOR_INDEX(position, count);
        return branches[position].get();
    }
    if (branch.next_link != BranchLink::transfer) {
        return nullptr;
    }
    auto const& connections = special_track->next_connections;
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(branch.next_branch));
    ASSERT_VECTOR_INDEX(position, connections.size());
    return connections[position].track;
}

BaseTrack* BranchTrack::previous_base_track() const {
    auto const& branches = special_track->branch_tracks;
    auto const count = branches.size();
    auto found = count;
    for (std::size_t index = 0; index < count; ++index) {
        if (branches[index].get() == this) {
            found = index;
            break;
        }
    }
    ASSERT(found != count);
    ASSERT_VECTOR_INDEX(found, count);
    auto const& branch = *branches[found];
    if (branch.previous_link == BranchLink::switched) {
        auto const switched = branch.previous_branch;
        if (switched == -1) {
            return nullptr;
        }
        auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(switched));
        ASSERT_VECTOR_INDEX(position, count);
        return branches[position].get();
    }
    if (branch.previous_link != BranchLink::transfer) {
        return nullptr;
    }
    auto const& connections = special_track->previous_connections;
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(branch.previous_branch));
    ASSERT_VECTOR_INDEX(position, connections.size());
    return connections[position].track;
}

void BranchTrack::placed_frame(engine::Matrix4x3rm<float>& out) const {
    auto world = special_track->frame;
    world *= local_frame;
    engine::convert(world, out);
}

void BranchTrack::four_dimensional_parameter_and_sky_light_factor_at(double* four_dimensional_parameter, float* sky_light_factor,
                                                                      StepCoord) const {
    if (four_dimensional_parameter != nullptr) {
        auto parameter = 0.0;
        if (special_track != nullptr && special_track->owner_coaster != nullptr) {
            parameter = special_track->owner_coaster->default_four_dimensional_parameter;
        }
        *four_dimensional_parameter = parameter;
    }
    if (sky_light_factor != nullptr) {
        *sky_light_factor = this->sky_light_factor;
    }
}

void BranchTrack::set_bezier_points(engine::Vector3<double> const& up, std::int32_t count, engine::Vector3<double> const* points) {
    ASSERT(count > 3);
    auto const point_count = static_cast<std::uint32_t>(count);
    bezier_points.resize(point_count);
    for (std::uint32_t index = 0; index != point_count; ++index) {
        bezier_points.data()[index] = points[index];
    }
    auto const start_direction = engine::normalized(points[1] - points[0]);
    auto const* const last_point = points + static_cast<std::uint32_t>(count - 1);
    auto const* const previous_point = points + static_cast<std::uint32_t>(count - 2);
    auto const end_direction = engine::normalized(*last_point - *previous_point);
    build_inverse_look_at_frame(points[0], start_direction, up, start_frame);
    build_inverse_look_at_frame(*last_point, end_direction, up, end_frame);
}

namespace {
constexpr auto BEZIER_STEPS_PER_SEGMENT = 64;
}

void BranchTrack::compute_step_point_positions() {
    step_points.clear();
    auto const segment_count = (bezier_points.size() - 1) / 3;
    auto const reserved_count = static_cast<std::int32_t>(segment_count * 65);
    step_points.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(reserved_count)));
    auto const segments = static_cast<std::int32_t>(segment_count);
    for (auto segment = 0; segment < segments; ++segment) {
        auto const first_point = static_cast<std::size_t>(static_cast<std::uint32_t>(segment * 3));
        for (auto step = 0; step <= BEZIER_STEPS_PER_SEGMENT; ++step) {
            auto position = 0.0;
            if (step == BEZIER_STEPS_PER_SEGMENT) {
                position = 1;
            } else if (step != 0) {
                position = static_cast<double>(step) * 0.015625;
            } else if (segment != 0) {
                continue;
            }
            if (step_points.size() >= INT32_MAX - 1) {
                engine::throw_runtime_exception("Too many steps");
            }
            auto& step_point = step_points.emplace_back();
            engine::Spline::ControlPoints<double> const control_points = {
                {bezier_points[first_point], bezier_points[first_point + 1], bezier_points[first_point + 2], bezier_points[first_point + 3]}};
            step_point.initialize(engine::Spline::evaluate_cubic_bezier(control_points, position));
        }
    }
}

void BranchTrack::compute_parallel_transport() {
    auto const count = static_cast<std::int32_t>(step_points.size());
    auto point = [&](std::int32_t index) -> StepPoint& {
        return step_points[static_cast<std::size_t>(index)];
    };
    engine::Vector3<double> incoming;
    for (auto index = 0; index < count; ++index) {
        if (index == 0) {
            point(0).orientation.set_from_matrix(start_frame);
            continue;
        }
        if (index == 1) {
            incoming = engine::normalized(travel_direction(start_frame));
        }
        auto const direction = index < count - 1 ? point(index + 1).position - point(index - 1).position : travel_direction(end_frame);
        point(index).transport_orientation(point(index - 1), incoming, engine::normalized(direction));
    }
}

BranchTrack::BranchTrack(NLSpecialTrack const* owner, std::string const& name) : segment_section{.section = NLSection{name}} {
    segment_section.segment.section = nullptr;
    special_track = owner;
    segment_section.section.type_changeable = false;
    segment_section.section.devices_enabled = false;
    step_points.clear();
    end_slopes_and_shifts = {};
    end_laterals = {};
    end_radii = {};
    local_frame = engine::Matrix4x3rm<double>::identity();
    movable_branch = false;
    closed_circuit = false;
    sky_light_factor = 1.0f;
    previous_link = BranchLink::none;
    next_link = BranchLink::none;
    previous_branch = -1;
    next_branch = -1;
    release_hosted_objects();
}

BranchTrack::~BranchTrack() {
    release_hosted_objects();
}

void BranchTrack::build_sections(std::int64_t index) {
    auto& part = segment_section_part();
    if (static_cast<std::uint32_t>(segmentation.sections.size()) != 1) {
        segmentation.sections.clear();
        segmentation.sections.reserve(1);
        segmentation.append_section(&part.section, {.value = 0.0});
    }
    part.segment.section = &part.section;
    part.section.range.range_end = {.value = upper_step_coord().value};
    part.section.range.range_over_end = false;
    if (static_cast<std::uint32_t>(segmentation.segments.size()) != 1) {
        segmentation.segments.clear();
        segmentation.segments.reserve(1);
        segmentation.append_segment(&part.segment, {.value = 0.0});
    }
    auto* const segment = segmentation.segments[0];
    segment->range.range_end = {.value = upper_step_coord().value};
    segment->range.range_over_end = false;
    segment->pick_index = index;
}

BranchTrack const* BranchTrack::as_branch_track() const {
    return this;
}

void BranchTrack::add_scene_object(engine::GameObject* object) {
    if (object == nullptr) {
        return;
    }
    auto* const moving = dynamic_cast<engine::MovingObject*>(object);
    auto const frame = moving != nullptr ? moving->local_frame : engine::Matrix4x3rm<float>::identity();
    auto* const moving_object = static_cast<engine::GameObject*>(moving);
    hosted_objects.push_back({.scene_object = engine::IntrusivePointer<engine::GameObject>::retained(object),
                              .object = engine::IntrusivePointer<engine::GameObject>::retained(moving_object),
                              .frame = frame});
    update_hosted_objects();
    object->add_to_octree();
}

void BranchTrack::update_hosted_objects() {
    if (!movable_branch) {
        return;
    }
    if (hosted_objects.empty() && frame_holder == nullptr) {
        return;
    }
    engine::Matrix4x3rm<double> special_frame = special_track->frame;
    special_frame *= local_frame;
    engine::Matrix4x3rm<float> converted;
    engine::convert(special_frame, converted);
    for (auto const& hosted : hosted_objects) {
        auto* const object = hosted.object.get();
        if (object == nullptr || !has_flag(object->flags, engine::GameObjectFlag::moving_object)) {
            continue;
        }
        auto world = converted;
        world *= hosted.frame;
        static_cast<engine::MovingObject*>(object)->set_local_frame(&world);
        object->update_hierarchy(true, false, 0);
    }
    if (frame_holder != nullptr) {
        frame_holder->set_frame(converted);
    }
}

void BranchTrack::detach_hosted_objects() {
    for (auto const& hosted : hosted_objects) {
        hosted.scene_object->remove_from_octree();
    }
    hosted_objects.clear();
}

void BranchTrack::release_hosted_objects() {
    for (auto const& hosted : hosted_objects) {
        hosted.scene_object->remove_from_octree();
    }
    hosted_objects.clear();
    frame_holder.reset();
}

void BranchTrack::set_frame_holder(std::unique_ptr<EditObject> holder) {
    if (holder == frame_holder) {
        return;
    }
    frame_holder.reset();
    frame_holder = std::move(holder);
    if (frame_holder == nullptr) {
        return;
    }
    update_hosted_objects();
}

engine::IntrusivePointer<NLTrackTrigger> BranchTrack::create_trigger(double position) {
    if (temporary_triggers == nullptr) {
        temporary_triggers = std::make_unique<std::vector<engine::IntrusivePointer<BaseTrack::TempTrackTrigger>>>();
    }
    auto* const created = new BaseTrack::TempTrackTrigger(position);
    engine::IntrusivePointer<NLTrackTrigger> result{created};
    temporary_triggers->push_back(engine::IntrusivePointer<BaseTrack::TempTrackTrigger>::retained(created));
    return result;
}

void BranchTrack::remove_temporary_trigger(NLTrackTrigger const* trigger) {
    if (trigger == nullptr) {
        return;
    }
    auto* const triggers = temporary_triggers.get();
    if (triggers == nullptr) {
        return;
    }
    auto const position = std::find_if(triggers->begin(), triggers->end(),
                                       [trigger](auto const& candidate) { return static_cast<NLTrackTrigger const*>(candidate.get()) == trigger; });
    if (position == triggers->end()) {
        return;
    }
    triggers->erase(position);
    if (!triggers->empty()) {
        return;
    }
    temporary_triggers.reset();
}
}
