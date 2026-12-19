#include "nolimits/commands/add_vertex_command.hpp"

#include "engine/allege.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/single_pick_index_pick_object.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_vertex.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t VERTEX_CHANGES = 1;

constexpr std::uint32_t TRACK_CHANGES = 4;

constexpr double HALF = 0.5;

struct VertexValues {
    double x;
    double y;
    double z;
    double weight;
};

VertexValues vertex_values(NLVertex const& vertex) {
    return {.x = vertex.position.x, .y = vertex.position.y, .z = vertex.position.z, .weight = vertex.weight};
}

VertexValues blend(VertexValues const& kept, double kept_factor, VertexValues const& neighbour, double neighbour_factor) {
    auto const kept_x = kept.x * kept_factor;
    auto const kept_y = kept.y * kept_factor;
    auto const kept_z = kept.z * kept_factor;
    auto const kept_weight = kept.weight * kept_factor;
    auto const neighbour_x = neighbour.x * neighbour_factor;
    auto const neighbour_y = neighbour.y * neighbour_factor;
    auto const neighbour_z = neighbour.z * neighbour_factor;
    auto const neighbour_weight = neighbour.weight * neighbour_factor;
    return {.x = kept_x + neighbour_x, .y = kept_y + neighbour_y, .z = kept_z + neighbour_z, .weight = kept_weight + neighbour_weight};
}

void store_values(NLVertex& vertex, VertexValues const& values) {
    vertex.position.x = values.x;
    vertex.position.y = values.y;
    vertex.position.z = values.z;
    vertex.weight = values.weight;
}
}

ModifiedVertex AddVertexCommand::modified_vertex(NLVertex const& vertex, std::int32_t index) {
    return {.position = vertex.position, .weight = vertex.weight, .vertex_index = index, .strict = vertex.strict};
}

engine::IntrusivePointer<NLCommand> AddVertexCommand::create(Park* park, std::int32_t coaster, std::int32_t track, std::int32_t vertex,
                                                             engine::Vector3<double> const* position, bool selected, bool smooths_neighbours,
                                                             bool strict, double weight) {
    auto* const created = new AddVertexCommand(park);
    created->coaster_index = coaster;
    created->track_index = track;
    created->vertex_index = vertex;
    created->position = *position;
    created->weight = weight;
    created->selected = selected;
    created->smooths_neighbours = smooths_neighbours;
    created->strict = strict;
    created->set_name("Add Vertex");
    return engine::IntrusivePointer<NLCommand>{created};
}

bool AddVertexCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    if (track_index == static_cast<std::int32_t>(coaster->custom_tracks.size())) {
        ASSERT(vertex_index == 0);
        created_track = true;
        coaster->add_custom_track(track_index);
    }
    auto* const track = coaster->custom_track_at(track_index);
    if (!smooths_neighbours) {
        track->add_vertex(vertex_index, position, strict, weight);
    } else {
        auto const vertex_count = static_cast<std::int32_t>(track->vertices.size());
        if (vertex_count >= 4 && vertex_index >= 2 && vertex_index <= vertex_count - 2) {
            auto* const previous = track->vertex(vertex_index - 1);
            auto const previous_values = vertex_values(*previous);
            auto const before_previous_values = vertex_values(*track->vertex(vertex_index - 2));
            auto const current_values = vertex_values(*track->vertex(vertex_index));
            auto const next_values = vertex_values(*track->vertex(vertex_index + 1));
            modified_vertices.push_back(modified_vertex(*previous, vertex_index - 1));
            store_values(*previous, blend(previous_values, 0x1.aaaaaap-1, before_previous_values, 0x1.555558p-3));
            auto* const current = track->vertex(vertex_index);
            modified_vertices.push_back(modified_vertex(*current, vertex_index));
            auto const half_previous_x = previous_values.x * HALF;
            auto const half_previous_y = previous_values.y * HALF;
            auto const half_previous_z = HALF * previous_values.z;
            auto const half_current_x = current_values.x * HALF;
            auto const half_current_y = current_values.y * HALF;
            auto const half_current_z = HALF * current_values.z;
            store_values(*current, blend(current_values, 0x1.aaaaaa8p-1, next_values, 0x1.555556p-3));
            engine::Vector3<double> const midpoint{
                .x = half_previous_x + half_current_x, .y = half_previous_y + half_current_y, .z = half_previous_z + half_current_z};
            track->add_vertex(vertex_index, midpoint, strict, 1.0);
        } else {
            track->add_vertex(vertex_index, position, strict, 1.0);
        }
        auto const point_count = static_cast<std::int32_t>(track->track_points.size());
        for (std::int32_t index = 0; point_count >= 1 && index != point_count; ++index) {
            auto* const point = track->track_point(index);
            auto const span_position = point->vertex_span_position;
            if (!(span_position >= static_cast<double>(vertex_index))) {
                continue;
            }
            moved_track_points.push_back({.vertex_span_position = span_position, .track_point_index = index});
            point->set_vertex_span_position(span_position + 1.0);
        }
    }
    track->vertex(vertex_index)->set_pick_selected(selected, 0);
    if (created_track) {
        coaster->add_changes(TRACK_CHANGES);
    }
    coaster->add_changes(VERTEX_CHANGES);
    return true;
}

void AddVertexCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const track = coaster->custom_track_at(track_index);
    track->remove_vertex(vertex_index);
    for (auto const& modified : modified_vertices) {
        ASSERT(modified.vertex_index >= 0 && modified.vertex_index < static_cast<std::int32_t>(track->vertices.size()));
        auto* const vertex = track->vertex(modified.vertex_index);
        vertex->position.x = modified.position.x;
        vertex->position.y = modified.position.y;
        vertex->position.z = modified.position.z;
        vertex->weight = modified.weight;
        vertex->strict = modified.strict;
    }
    for (auto const& moved : moved_track_points) {
        ASSERT(moved.track_point_index >= 0 && moved.track_point_index < static_cast<std::int32_t>(track->track_points.size()));
        track->track_point(moved.track_point_index)->set_vertex_span_position(moved.vertex_span_position);
    }
    if (created_track) {
        coaster->remove_custom_track(track_index);
        coaster->add_changes(TRACK_CHANGES);
    }
    coaster->add_changes(VERTEX_CHANGES);
}
}
