#include "nolimits/commands/compute_restrictions_command.hpp"

#include "engine/allege.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park.hpp"
#include "nolimits/track_vertex.hpp"

#include <cstdint>

namespace nolimits {
ComputeRestrictionsCommand::ComputeRestrictionsCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_track_index)
    : ParkCommand(owner), coaster_index(new_coaster_index), track_index(new_track_index) {
    set_name("Compute restrictions");
}

void ComputeRestrictionsCommand::remember_vertex(NLVertex const& vertex, std::int32_t vertex_index) {
    restrictions.push_back({.position = vertex.position, .weight = vertex.weight, .vertex_index = vertex_index});
}

bool ComputeRestrictionsCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    return coaster->compute_restrictions(track_index, this);
}

void ComputeRestrictionsCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    for (auto remaining = restrictions.size(); remaining != 0; --remaining) {
        auto* const track = coaster->custom_track_at(track_index);
        auto const& restriction = restrictions[remaining - 1];
        ASSERT(restriction.vertex_index >= 0 && restriction.vertex_index < static_cast<std::int32_t>(track->vertices.size()));
        auto* const vertex = track->vertex(restriction.vertex_index);
        vertex->position = restriction.position;
        vertex->weight = restriction.weight;
    }
    restrictions.clear();
}
}
