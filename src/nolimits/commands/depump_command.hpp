#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/depump_run.hpp"
#include "nolimits/depump_target.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

struct NLCoaster;
struct Park;

struct DepumpNeighbor {
    engine::Vector3<double> position;
    double weight = 0;
    std::int32_t track_index = 0;
    std::int32_t vertex_index = 0;
};

struct DepumpCurveSample {
    double length;
    double tangent_x;
    double tangent_y;
    double tangent_z;
    double curvature_x;
    double curvature_y;
    double curvature_z;
};

struct DepumpVerticesCommand : ParkCommand {
    double initial_measure = 0;
    std::int32_t coaster_index = 0;
    std::vector<DepumpTarget> targets;
    std::vector<DepumpNeighbor> neighbors;
    std::vector<DepumpRun> runs;
    std::vector<DepumpCurveSample> curve_samples;

    DepumpVerticesCommand(Park* owner, std::int32_t coaster, std::int32_t const* parameter);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    double measure_pump(NLCoaster* coaster, bool curve_only);
    void restore_neighbor_vertices(NLCoaster* coaster);
    bool optimize_vertices(engine::JobState* job_state, NLCoaster* coaster, double* measure);
    void restore_target_vertices(NLCoaster* coaster);
    void capture_vertices(NLCoaster* coaster);
};

engine::IntrusivePointer<NLCommand> create_depump_command(Park* park, std::int32_t coaster_index, std::int32_t const* depump_parameter);

}
