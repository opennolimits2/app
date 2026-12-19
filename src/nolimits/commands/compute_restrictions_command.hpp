#pragma once

#include "engine/vector.hpp"
#include "nolimits/commands/park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct Park;
struct NLVertex;

struct VertexRestriction {
    engine::Vector3<double> position;
    double weight = 0;
    std::int32_t vertex_index = 0;
};

struct ComputeRestrictionsCommand : ParkCommand {
    ComputeRestrictionsCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_track_index);

    std::vector<VertexRestriction> restrictions;
    std::int32_t coaster_index;
    std::int32_t track_index;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    void remember_vertex(NLVertex const& vertex, std::int32_t vertex_index);
};
}
