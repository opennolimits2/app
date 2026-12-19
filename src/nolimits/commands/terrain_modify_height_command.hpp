#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct TerrainEditRecord;

struct TerrainModifyHeightCommand : ParkCommand {
    std::unique_ptr<TerrainEditRecord> record;
    bool executed = false;

    explicit TerrainModifyHeightCommand(Park* owner);
    ~TerrainModifyHeightCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    void modify(std::int32_t amount, std::int32_t influence_size, bool smooth_result, bool limit_to_extremes);
};
}
