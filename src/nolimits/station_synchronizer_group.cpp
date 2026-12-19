#include "nolimits/station_synchronizer_group.hpp"

#include "nolimits/section.hpp"
#include "nolimits/station_synchronizer_entry.hpp"

#include <algorithm>
#include <vector>

namespace nolimits {
bool StationSynchronizerGroup::covers_entries(StationSynchronizerGroup const& other) const {
    if (entries.size() != other.entries.size()) {
        return false;
    }
    for (auto const& entry : entries) {
        auto const found = std::any_of(other.entries.begin(), other.entries.end(),
                                       [&entry](StationSynchronizerEntry const& candidate) { return candidate.section == entry.section; });
        if (!found) {
            return false;
        }
    }
    return true;
}

StationSynchronizerGroup::StationSynchronizerGroup(NLSection const* first_section) {
    entries.emplace_back(first_section);
}
}
