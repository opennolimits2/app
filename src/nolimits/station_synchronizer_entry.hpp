#pragma once

#include "nolimits/various_types.hpp"

namespace nolimits {
struct StationSynchronizerEntry {
    NLSection const* section = nullptr;
    bool ready = false;

    StationSynchronizerEntry() = default;
    explicit StationSynchronizerEntry(NLSection const* first_section) : section(first_section) {}
};
}
