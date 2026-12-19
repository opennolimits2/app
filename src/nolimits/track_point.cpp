#include "nolimits/track_point.hpp"

#include "engine/angle.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/nl4d_parameter_point.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/pick_mementos.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/scene_object_memento.hpp"
#include "nolimits/section_separator_point.hpp"
#include "nolimits/segment_separator_point.hpp"
#include "nolimits/single_pick_index_pick_object.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_point.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <string>

namespace nolimits {
TrackPoint::TrackPoint(double vertex_span_position, bool uses_first_trace)
    : vertex_span_position(vertex_span_position), uses_first_trace(uses_first_trace) {
}

void TrackPoint::description_text(std::string* description) const {
    auto* const track = base_track;
    if (track == nullptr) {
        description->clear();
        return;
    }
    auto* const units = unit_system().get();
    auto const coord = track->step_coord_from_vertex_span_position(vertex_span_position);
    auto const distance = track->trace_distance(TrackTrace::heartline, coord);
    std::array<char, 0x100> buffer;
    auto const resolution = units->length_to_unit(0.01);
    if (!(resolution >= 0x1p-22)) {
        buffer[0] = 0;
    } else {
        auto const decimals = static_cast<std::uint32_t>(engine::saturating_truncation(std::ceil(std::log10(1.0 / resolution))));
        units->format_length(distance, decimals, 0x100, buffer.data());
    }
    description->assign(buffer.data());
    description->append(" On Main Spline");
}

namespace {
constexpr std::uint32_t TRACK_POINT_CHANGES = 8;
}

bool TrackPoint::move_along_trace(TrackTrace trace_index, engine::Vector3<double> const* moved_position, engine::Vector3<double> const* delta) {
    double found_step_coord;
    if (!base_track->nearest_step_coord(trace_index, false, moved_position, &found_step_coord, 0.0)) {
        return false;
    }
    auto const new_vertex_span_position = base_track->vertex_span_position_from_step_coord(StepCoord{found_step_coord});
    auto* const track = base_track;
    auto const move_length = std::sqrt(delta->z * delta->z + (delta->x * delta->x + delta->y * delta->y));
    auto const current_coord = track->step_coord_from_vertex_span_position(vertex_span_position);
    auto const new_coord = track->step_coord_from_vertex_span_position(new_vertex_span_position);
    auto const& trace = track->trace(trace_index);
    auto const current_distance = trace.distance_at(current_coord);
    auto const new_distance = trace.distance_at(new_coord);
    auto const travelled = shortest_track_distance(track->closed_circuit, trace.total_length, current_distance, new_distance);
    if (!(travelled <= move_length + move_length)) {
        return false;
    }
    vertex_span_position = new_vertex_span_position;
    ignored = base_track->has_nearby_track_point(this);
    auto* const coaster = const_cast<NLCoaster*>(base_track->coaster());
    coaster->add_changes(TRACK_POINT_CHANGES);
    return true;
}

engine::IntrusivePointer<engine::RefObject> TrackPoint::create_pick_memento(std::uint64_t index, std::uint64_t argument) {
    engine::IntrusivePointer<engine::RefObject> result;
    if (index != 0) {
        return result;
    }
    auto const selected = pick_selected(0);
    auto const* const roll = as_roll_point();
    auto* const memento = new TrackPointPickMemento(0, argument, selected);
    memento->payload.vertex_span_position = vertex_span_position;
    memento->payload.position = position;
    memento->payload.ignored = ignored;
    if (roll != nullptr) {
        memento->payload.roll_angle_in_degrees = roll->angle_in_degrees;
        memento->payload.roll_vertical = roll->vertical;
        memento->payload.roll_strict = roll->strict;
    }
    result.reset(memento);
    return result;
}

bool TrackPoint::restore_pick_memento(engine::RefObject* memento) {
    if (memento == nullptr) {
        report_wrong_memento_class();
    }
    auto const* const restored = dynamic_cast<TrackPointPickMemento*>(memento);
    if (restored == nullptr) {
        report_wrong_memento_class();
    }
    if (restored->pick_index != 0) {
        return false;
    }
    vertex_span_position = restored->payload.vertex_span_position;
    position = restored->payload.position;
    ignored = restored->payload.ignored;
    auto* const roll = as_roll_point();
    if (roll != nullptr) {
        roll->angle_in_degrees = restored->payload.roll_angle_in_degrees;
        roll->vertical = restored->payload.roll_vertical;
        roll->strict = restored->payload.roll_strict;
    }
    if (base_track != nullptr) {
        auto* const coaster = const_cast<NLCoaster*>(base_track->coaster());
        coaster->add_changes(TRACK_POINT_CHANGES);
    }
    return true;
}

bool TrackPoint::modify_pick(engine::RefObject* memento, PickMoveType type, engine::Vector3<double> const* delta) {
    if (memento == nullptr) {
        report_wrong_memento_class();
    }
    auto const* const modified = dynamic_cast<TrackPointPickMemento*>(memento);
    if (modified == nullptr) {
        report_wrong_memento_class();
    }
    engine::Vector3<double> const moved_position = {.x = modified->payload.position.x + delta->x,
                                                  .y = modified->payload.position.y + delta->y,
                                                  .z = modified->payload.position.z + delta->z};
    auto const moves_along_first_trace = uses_first_trace;
    if (type == PickMoveType::move_along_heartline && moves_along_first_trace) {
        return move_along_trace(TrackTrace::heartline, &moved_position, delta);
    }
    if (type == PickMoveType::move_along_center && !moves_along_first_trace) {
        return move_along_trace(TrackTrace::center, &moved_position, delta);
    }
    return false;
}

void TrackPoint::frame_and_step_coord(engine::Matrix4x3rm<double>* frame, double* step_coord) const {
    auto* const base_track = this->base_track;
    if (base_track == nullptr) {
        *frame = engine::Matrix4x3rm<double>::identity();
        *step_coord = 0;
        return;
    }
    auto const trace_index = static_cast<TrackTrace>(uses_first_trace ^ 1);
    auto const coord = base_track->step_coord_from_vertex_span_position(vertex_span_position);
    *step_coord = coord.value;
    base_track->matrix_at(trace_index, coord, true, *frame);
}

double TrackPoint::vertex_span_position_on_track(CustomTrack const* track) {
    auto const span_position = vertex_span_position;
    if (track == nullptr) {
        return span_position;
    }
    auto* const roll_point = as_roll_point();
    if (roll_point == nullptr) {
        return span_position;
    }
    if (roll_point->is_track_start) {
        return 0.0;
    }
    if (!roll_point->is_track_end) {
        return span_position;
    }
    if (track->closed_circuit) {
        return span_position;
    }
    auto const vertex_count = static_cast<std::int32_t>(track->vertices.size());
    if (vertex_count == 0) {
        return 0.0;
    }
    return static_cast<double>(vertex_count - 1);
}

void TrackPoint::update_placement() {
    if (base_track == nullptr) {
        return;
    }
    auto const trace_index = static_cast<TrackTrace>(uses_first_trace ^ 1);
    auto const step_coord = base_track->step_coord_from_vertex_span_position(vertex_span_position);
    engine::Matrix4x3rm<double> frame;
    base_track->matrix_at(trace_index, step_coord, true, frame);
    position = {frame.rows[0][3], frame.rows[1][3], frame.rows[2][3]};
    update_rail_connector(&frame, base_track, &step_coord.value);
}

bool TrackPoint::supports_move_type(PickMoveType type, std::uint64_t) const {
    if (!uses_first_trace) {
        return type == PickMoveType::move_along_center;
    }
    return type == PickMoveType::move_along_heartline;
}

engine::Vector3<float> TrackPoint::pick_position(std::uint64_t) const {
    return {static_cast<float>(position.x), static_cast<float>(position.y), static_cast<float>(position.z)};
}

TrackPoint* TrackPoint::as_track_point() {
    return this;
}

void TrackPoint::update_rail_connector(engine::Matrix4x3rm<double> const*, BaseTrack*, double const*) {
}

SupportTrackPoint* TrackPoint::as_support_track_point() {
    return nullptr;
}

SupportRailConnector* TrackPoint::support_rail_connector() {
    auto* const support_point = as_support_track_point();
    if (support_point == nullptr) {
        return nullptr;
    }
    return support_point->rail_connector.get();
}

RollPoint* TrackPoint::as_roll_point() {
    return nullptr;
}

NL4DParameterPoint* TrackPoint::as_four_dimensional_parameter_point() {
    return nullptr;
}

TrackTriggerPoint* TrackPoint::as_track_trigger_point() {
    return nullptr;
}

SegmentSeparatorPoint* TrackPoint::as_separator_point() {
    return nullptr;
}

SectionSeparatorPoint* TrackPoint::as_section_separator_point() {
    return nullptr;
}

void TrackPoint::set_vertex_span_position(double position) {
    vertex_span_position = position;
}
}
