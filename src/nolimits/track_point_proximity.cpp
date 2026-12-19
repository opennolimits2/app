#include "nolimits/base_track.hpp"
#include "nolimits/track.hpp"

#include "nolimits/nl4d_parameter_point.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/segment_separator_point.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_point.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr double ROLL_POINT_CLEARANCE = 0.2;
constexpr double SEPARATOR_CLEARANCE = 1.0;

}

template <typename PointKind>
bool BaseTrack::conflicts_with_other_point_of_kind(Trace const& trace, TrackPoint const* point, double total_length, double distance,
                                                     bool closed, PointKind (TrackPoint::*point_kind)(), double clearance) {
    for (auto const& other : track_points) {
        if (other.get() == point) {
            continue;
        }
        auto const other_coord = step_coord_from_vertex_span_position(other->vertex_span_position);
        if ((other.get()->*point_kind)() == nullptr) {
            continue;
        }
        if (shortest_track_distance(closed, total_length, distance, trace.distance_at(other_coord)) < clearance) {
            return true;
        }
    }
    return false;
}

bool BaseTrack::has_nearby_track_point(TrackPoint* point) {
    auto const coord = step_coord_from_vertex_span_position(point->vertex_span_position);
    auto* const roll_point = point->as_roll_point();
    auto* const separator_point = point->as_separator_point();
    auto* const four_dimensional_point = point->as_four_dimensional_parameter_point();
    auto* const trigger_point = point->as_track_trigger_point();
    auto const& trace = this->trace(separator_point != nullptr ? TrackTrace::center : TrackTrace::heartline);
    auto const distance = trace.distance_at(coord);
    auto const total_length = trace.total_length;
    auto const closed = closed_circuit != 0;
    if (!closed) {
        if (roll_point != nullptr) {
            if (shortest_track_distance(false, total_length, distance, 0.0) < ROLL_POINT_CLEARANCE) {
                return true;
            }
            if (shortest_track_distance(false, total_length, distance, total_length) < ROLL_POINT_CLEARANCE) {
                return true;
            }
        } else if (separator_point != nullptr) {
            if (shortest_track_distance(false, total_length, distance, 0.0) < SEPARATOR_CLEARANCE) {
                return true;
            }
            if (shortest_track_distance(false, total_length, distance, total_length) < SEPARATOR_CLEARANCE) {
                return true;
            }
        }
    }
    if (track_points.empty()) {
        return false;
    }
    if (roll_point != nullptr) {
        return conflicts_with_other_point_of_kind(trace, point, total_length, distance, closed, &TrackPoint::as_roll_point,
                                                  ROLL_POINT_CLEARANCE);
    }
    if (separator_point != nullptr) {
        return conflicts_with_other_point_of_kind(trace, point, total_length, distance, closed, &TrackPoint::as_separator_point,
                                                  SEPARATOR_CLEARANCE);
    }
    if (four_dimensional_point != nullptr) {
        return conflicts_with_other_point_of_kind(trace, point, total_length, distance, closed,
                                                  &TrackPoint::as_four_dimensional_parameter_point, ROLL_POINT_CLEARANCE);
    }
    if (trigger_point != nullptr) {
        return conflicts_with_other_point_of_kind(trace, point, total_length, distance, closed, &TrackPoint::as_track_trigger_point,
                                                  ROLL_POINT_CLEARANCE);
    }
    for (auto const& other : track_points) {
        if (other.get() != point) {
            step_coord_from_vertex_span_position(other->vertex_span_position);
        }
    }
    return false;
}
}
