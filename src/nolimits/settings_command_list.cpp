#include "nolimits/settings_command_list.hpp"

#include "engine/allege.hpp"
#include "engine/properties.hpp"
#include "engine/scalar_math.hpp"
#include "engine/text_format.hpp"
#include "nolimits/settings_command.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace nolimits {
SettingsCommand& SettingsCommandList::add_command(SettingsCommand const& added) {
    ASSERT(commands.size() < std::size_t(INT32_MAX - 1));
    commands.push_back(added);
    return commands.back();
}

SettingsCommand& SettingsCommandList::command(std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, commands.size());
    return commands[position];
}

SettingsCommand const* SettingsCommandList::find_command(std::uint8_t identifier) const {
    auto const found = std::ranges::find(commands, identifier, &SettingsCommand::identifier);
    if (found == commands.end()) {
        return nullptr;
    }
    return &*found;
}
}
