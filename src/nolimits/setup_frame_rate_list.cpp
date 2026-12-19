#include "nolimits/setup_dialog.hpp"

#include "nolimits/main.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace nolimits {
std::int32_t SetupFrameRateList::mapped_value(std::int32_t value) const {
    for (auto const& mapping : mappings) {
        if (mapping.value == value) {
            return mapping.mapped_value;
        }
    }
    return value;
}

std::int32_t SetupFrameRateList::index_from_value(std::int32_t value) const {
    std::int32_t index = 0;
    for (auto const& option : options) {
        if (option.value == value) {
            return index;
        }
        ++index;
    }
    index = 0;
    for (auto const& option : options) {
        if (option.is_default) {
            return index;
        }
        ++index;
    }
    return -1;
}

std::int32_t SetupFrameRateList::value_at(std::int32_t index) const {
    if (index >= 0 && static_cast<std::uint32_t>(index) < options.size()) {
        return options[static_cast<std::uint32_t>(index)].value;
    }
    for (auto const& option : options) {
        if (option.is_default) {
            return option.value;
        }
    }
    return 0;
}

void SetupFrameRateList::add_frame_rate(char const* name, std::int32_t value, bool is_default) {
    options.push_back({.name = name, .value = value, .is_default = is_default});
}
}
