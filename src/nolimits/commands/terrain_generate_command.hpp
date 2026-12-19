#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct TerrainEditRecord;

struct TerrainGenerateCommand : ParkCommand {
    std::unique_ptr<TerrainEditRecord> record;
    std::vector<float> heights;
    std::int32_t width = 0;
    std::int32_t depth = 0;

    TerrainGenerateCommand(Park* owner, float const* generated_heights, std::int32_t generated_width, std::int32_t generated_depth);
    ~TerrainGenerateCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
