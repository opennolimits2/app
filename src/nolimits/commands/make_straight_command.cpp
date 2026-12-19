#include "nolimits/commands/make_straight_command.hpp"

#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park.hpp"
#include "nolimits/track_vertex.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t VERTEX_CHANGES = 1;
}

MakeStraightCommand::MakeStraightCommand(Park* owner, bool two_dimensional_mode, engine::Plane<double> const* projection_plane, std::int32_t coaster,
                                             std::int32_t track, std::int32_t first_vertex, std::int32_t last_vertex)
    : ParkCommand(owner),
      plane(*projection_plane),
      coaster_index(coaster),
      track_index(track),
      first_vertex_index(first_vertex),
      last_vertex_index(last_vertex),
      two_dimensional(two_dimensional_mode),
      first_execution(true) {
}

bool MakeStraightCommand::execute(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto* const track = coaster->custom_track_at(track_index);
    if (!first_execution) {
        for (auto const& entry : straightened_vertices) {
            track->vertex(entry.vertex_index)->position = entry.straightened_position;
        }
        coaster->add_changes(VERTEX_CHANGES);
        return true;
    }
    set_name(!two_dimensional ? "Make Straight" : "Make Straight 2D");
    first_execution = false;
    auto const first = first_vertex_index;
    if (first < 0) {
        return false;
    }
    auto const last = last_vertex_index;
    if (first == last) {
        return false;
    }
    auto const vertex_count = static_cast<std::int32_t>(track->vertices.size());
    if (first >= vertex_count) {
        return false;
    }
    if (last < 0) {
        return false;
    }
    if (last >= vertex_count) {
        return false;
    }
    auto first_position = track->vertex(first)->position;
    auto last_position = track->vertex(last)->position;
    if (two_dimensional != 0) {
        first_position = plane.projected(first_position);
        last_position = plane.projected(last_position);
    }
    auto const forward = last - first > 0;
    auto const steps = forward ? last - first : last - first + vertex_count;
    auto const index_at = [&](std::int32_t step) {
        if (forward) {
            return first + step;
        }
        return (first + step) % vertex_count;
    };
    double total = 0;
    auto previous = first_position;
    for (std::int32_t step = 1; step <= steps; ++step) {
        auto position = track->vertex(index_at(step))->position;
        if (two_dimensional != 0) {
            position = plane.projected(position);
        }
        total = total + engine::length(position - previous);
        previous = position;
    }
    if (!(total > 0.0)) {
        return false;
    }
    auto const direction = last_position - first_position;
    auto const repositioned_steps = forward ? steps - 1 : steps;
    previous = first_position;
    double accumulated = 0;
    for (std::int32_t step = 1; step <= repositioned_steps; ++step) {
        auto const index = index_at(step);
        auto* const vertex = track->vertex(index);
        auto const old_position = vertex->position;
        auto position = old_position;
        double plane_distance = 0;
        if (two_dimensional != 0) {
            position = plane.projected(old_position);
            plane_distance = plane.normal.x * old_position.x + plane.normal.y * old_position.y + plane.normal.z * old_position.z + plane.offset;
        }
        accumulated = accumulated + engine::length(position - previous);
        auto const fraction = accumulated / total;
        auto straightened = first_position + direction * fraction;
        if (two_dimensional != 0) {
            straightened = straightened + plane.normal * plane_distance;
        }
        vertex->position = straightened;
        straightened_vertices.push_back({.previous_position = old_position, .straightened_position = straightened, .vertex_index = index});
        previous = position;
    }
    if (straightened_vertices.empty()) {
        return false;
    }
    coaster->add_changes(VERTEX_CHANGES);
    return true;
}

void MakeStraightCommand::undo(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto* const track = coaster->custom_track_at(track_index);
    for (auto const& entry : straightened_vertices) {
        track->vertex(entry.vertex_index)->position = entry.previous_position;
    }
    coaster->add_changes(VERTEX_CHANGES);
}
}
