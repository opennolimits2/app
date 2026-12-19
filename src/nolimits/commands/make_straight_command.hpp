#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/commands/park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

struct Park;

struct StraightenedVertex {
    engine::Vector3<double> previous_position;
    engine::Vector3<double> straightened_position;
    std::int32_t vertex_index = 0;
};

struct MakeStraightCommand : ParkCommand {
    std::vector<StraightenedVertex> straightened_vertices;
    engine::Plane<double> plane;
    std::int32_t coaster_index = 0;
    std::int32_t track_index = 0;
    std::int32_t first_vertex_index = 0;
    std::int32_t last_vertex_index = 0;
    bool two_dimensional = false;
    bool first_execution = false;

    MakeStraightCommand(Park* owner, bool two_dimensional_mode, engine::Plane<double> const* projection_plane, std::int32_t coaster, std::int32_t track,
                          std::int32_t first_vertex, std::int32_t last_vertex);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};

}
