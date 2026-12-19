#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/command.hpp"
#include "nolimits/station_synchronizer_entry.hpp"
#include "nolimits/various_types.hpp"

#include <map>
#include <vector>

namespace nolimits {
struct StationSynchronizerGroup {
    std::vector<StationSynchronizerEntry> entries;
    std::vector<NLSection const*> sections;
    bool synchronized = false;

    StationSynchronizerGroup() = default;
    explicit StationSynchronizerGroup(NLSection const* first_section);

    bool covers_entries(StationSynchronizerGroup const& other) const;
};
}
