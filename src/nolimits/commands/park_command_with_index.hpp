#pragma once

#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct ParkCommandWithIndex : ParkCommand {
    using ParkCommand::ParkCommand;

    virtual std::int32_t inserted_element_index() const = 0;
};
}
