#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/script_collection.hpp"
#include "nolimits/train_setup.hpp"
#include "nolimits/coaster_properties_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
struct CoasterPropertiesDialogData;
struct NLCoaster;
struct Park;

struct CoasterPropertiesCommand : ParkCommand {
    bool first_execution = true;
    bool was_frozen = false;
    bool changed = false;
    std::int32_t coaster_index = 0;
    CoasterPropertiesState edited;
    CoasterPropertiesState original;

    CoasterPropertiesCommand(Park* owner, std::int32_t index, bool coaster_frozen);
    ~CoasterPropertiesCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
