#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
struct AlphanizerEntry {
    std::string name;
    std::int32_t value = 0;
    bool is_default = false;

    AlphanizerEntry() = default;

    AlphanizerEntry(AlphanizerEntry&& other) noexcept : name(std::move(other.name)), value(other.value), is_default(other.is_default) {
    }
};
}
