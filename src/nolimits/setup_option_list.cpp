#include "nolimits/setup_dialog.hpp"

#include "nolimits/main.hpp"

#include <cstdint>

namespace nolimits {
std::uint8_t SetupOptionList::mapped_value(std::uint8_t value) const {
    for (auto const& mapping : mappings) {
        if (mapping.value == value) {
            return mapping.mapped_value;
        }
    }
    return value;
}

std::int32_t SetupOptionList::index_from_value(std::uint8_t value) const {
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

std::uint8_t SetupOptionList::value_at(std::int32_t index) const {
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
}
