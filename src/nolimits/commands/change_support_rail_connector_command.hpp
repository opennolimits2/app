#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/support_handle.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct Park;

struct RailConnectorEntry {
    SupportHandle locator;
    std::int32_t previous_kind = 0;
    double previous_size = 0;
};

struct ChangeSupportRailConnectorTypeOrSizeCommand : ParkCommand {
    std::vector<RailConnectorEntry> entries;
    double size = 0;
    std::int32_t coaster_index = 0;
    std::int32_t kind = 0;
    bool changes_type = false;
    bool changes_size = false;

    ChangeSupportRailConnectorTypeOrSizeCommand(Park* owner, std::int32_t new_coaster_index, bool new_changes_type, std::int32_t new_kind,
                                                  bool new_changes_size, double new_size);
    ~ChangeSupportRailConnectorTypeOrSizeCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
