#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/vector.hpp"
#include "nolimits/commands/park_command_with_index.hpp"
#include "nolimits/path_data.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct Park;
struct TerrainEditRecord;

struct AddPathCommand : ParkCommandWithIndex {
    static engine::IntrusivePointer<NLCommand> create(Park* owner, PathData const* new_data);

    PathData data;
    std::int32_t path_index = -1;
    std::unique_ptr<TerrainEditRecord> terrain_record;

    AddPathCommand(Park* owner, PathData const* new_data);
    ~AddPathCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    std::int32_t inserted_element_index() const override;
};

}
