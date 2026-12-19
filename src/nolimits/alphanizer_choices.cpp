#include "nolimits/alphanizer_dialog.hpp"

#include "nolimits/alphanizer_entry.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
std::int32_t AlphanizerChoices::index_from_value(std::int32_t value) const {
    auto resolved = value;
    for (auto const& alias : aliases) {
        if (alias.from == value) {
            resolved = alias.to;
            break;
        }
    }
    auto const first = entries.begin();
    auto const last = entries.end();
    if (first == last) {
        return -1;
    }
    std::int32_t index = 0;
    for (auto entry = first; entry != last; ++entry, ++index) {
        if (entry->value == resolved) {
            return index;
        }
    }
    index = 0;
    for (auto entry = first; entry != last; ++entry, ++index) {
        if (entry->is_default) {
            return index;
        }
    }
    return -1;
}

std::int32_t AlphanizerChoices::value_of_selection(std::int32_t selection) const {
    auto const first = entries.begin();
    auto const last = entries.end();
    if (selection >= 0 && static_cast<std::uint64_t>(static_cast<std::uint32_t>(selection)) < entries.size()) {
        return first[selection].value;
    }
    for (auto entry = first; entry != last; ++entry) {
        if (entry->is_default) {
            return entry->value;
        }
    }
    return 0;
}

void AlphanizerChoices::add_choice(char const* name, std::int32_t value, bool is_default) {
    auto& entry = entries.emplace_back();
    entry.name.assign(name);
    entry.value = value;
    entry.is_default = is_default;
}
}
