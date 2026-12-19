#pragma once

#include "engine/file_path.hpp"
#include "nolimits/settings_command.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct SettingsCommandList {
    std::vector<SettingsCommand> commands;

    SettingsCommand& add_command(SettingsCommand const& command);
    SettingsCommand& command(std::int32_t index);
    void resolve_conflicts();
    SettingsCommand const* find_command(std::uint8_t identifier) const;
};
}
