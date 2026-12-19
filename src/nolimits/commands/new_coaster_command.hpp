#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {

struct Park;

struct NewCoasterCommand : ParkCommand {
    std::string name;
    std::int32_t previous_coaster_index = -1;

    NewCoasterCommand(Park* owner, char const* text);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};

}
