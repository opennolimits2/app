#pragma once

#include "nolimits/commands/park_command.hpp"

namespace nolimits {
struct ExtendedModifyParkCommand : ParkCommand {
    using ParkCommand::ParkCommand;

    virtual void start_modifying() = 0;
    virtual void modify_to(double value) = 0;
    virtual void stop_modifying() = 0;
};
}
