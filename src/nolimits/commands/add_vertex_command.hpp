#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/commands/park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

struct Park;
struct NLVertex;

struct MovedTrackPoint {
    double vertex_span_position = 0;
    std::int32_t track_point_index = 0;
};

struct ModifiedVertex {
    engine::Vector3<double> position;
    double weight = 0;
    std::int32_t vertex_index = 0;
    bool strict = false;
};

struct AddVertexCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::int32_t coaster, std::int32_t track, std::int32_t vertex,
                                                    engine::Vector3<double> const* position, bool selected, bool smooths_neighbours,
                                                    bool strict, double weight);

    using ParkCommand::ParkCommand;
    std::int32_t coaster_index = 0;
    std::int32_t track_index = 0;
    std::int32_t vertex_index = 0;
    engine::Vector3<double> position;
    double weight = 0;
    bool selected = false;
    bool smooths_neighbours = false;
    bool strict = false;
    bool created_track = false;
    std::vector<MovedTrackPoint> moved_track_points;
    std::vector<ModifiedVertex> modified_vertices;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;

private:
    static ModifiedVertex modified_vertex(NLVertex const& vertex, std::int32_t index);
};

}
