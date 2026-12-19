#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/command.hpp"
#include "nolimits/station_synchronizer_group.hpp"
#include "nolimits/various_types.hpp"

#include <map>
#include <vector>

namespace nolimits {
struct StationSynchronizer {
    std::vector<StationSynchronizerGroup> groups;

    void set_station_ready(NLSection const* section);
    void clear_station_ready(NLSection const* section);
    bool synchronized_stations_ready(NLSection const* section) const;
    void release_synchronized_groups();
    void update_synchronized_groups();
    void add_section(NLSection const* section);
    void link_groups();
    void mark_station(NLSection const* section, bool ready);

private:
    static void merge_equal_groups(std::vector<StationSynchronizerGroup>& merged_groups);
    static void merge_new_groups(std::vector<StationSynchronizerGroup>& merged_groups);
};
}
