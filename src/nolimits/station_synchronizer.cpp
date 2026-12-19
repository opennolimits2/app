#include "nolimits/station_synchronizer.hpp"

#include "nolimits/section.hpp"
#include "nolimits/station_synchronizer_entry.hpp"
#include "nolimits/station_synchronizer_group.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
void StationSynchronizer::mark_station(NLSection const* section, bool ready) {
    for (auto& group : groups) {
        for (auto& entry : group.entries) {
            if (entry.section == section) {
                entry.ready = ready;
            }
        }
    }
}

void StationSynchronizer::set_station_ready(NLSection const* section) {
    mark_station(section, true);
}

void StationSynchronizer::clear_station_ready(NLSection const* section) {
    mark_station(section, false);
}

bool StationSynchronizer::synchronized_stations_ready(NLSection const* section) const {
    auto const& synchronized_stations = section->settings.synchronized_stations;
    if (synchronized_stations.empty()) {
        return true;
    }
    auto found = false;
    for (auto const& group : groups) {
        for (auto const* member : group.sections) {
            if (member != section) {
                continue;
            }
            found = true;
            if (group.synchronized) {
                return true;
            }
        }
    }
    return !found;
}

void StationSynchronizer::release_synchronized_groups() {
    for (auto& group : groups) {
        if (!group.synchronized) {
            continue;
        }
        for (auto& entry : group.entries) {
            entry.ready = false;
        }
        group.synchronized = false;
    }
}

void StationSynchronizer::update_synchronized_groups() {
    for (auto& group : groups) {
        auto all_ready = true;
        for (auto const& entry : group.entries) {
            if (!entry.ready) {
                all_ready = false;
                break;
            }
        }
        group.synchronized = all_ready;
    }
}

namespace {
using Groups = std::vector<StationSynchronizerGroup>;
}

void StationSynchronizer::merge_equal_groups(std::vector<StationSynchronizerGroup>& merged_groups) {
    for (auto current = merged_groups.size(); current > 2; --current) {
        auto const group = merged_groups.begin() + (current - 1);
        for (auto candidate = current - 2; candidate != 0; --candidate) {
            if (!group->covers_entries(merged_groups[candidate - 1])) {
                continue;
            }
            merged_groups.erase(group);
            break;
        }
    }
}

void StationSynchronizer::merge_new_groups(std::vector<StationSynchronizerGroup>& merged_groups) {
    for (auto current = merged_groups.size(); current > 1; --current) {
        auto const group = merged_groups.begin() + (current - 1);
        auto const* const first_section = group->entries.front().section;
        for (auto candidate = current - 2; candidate != 0; --candidate) {
            auto& target = merged_groups[candidate - 1];
            if (target.entries.front().section != first_section) {
                continue;
            }
            for (auto const* const section : group->sections) {
                if (std::find(target.sections.begin(), target.sections.end(), section) == target.sections.end()) {
                    target.sections.emplace_back(section);
                }
            }
            merged_groups.erase(group);
            break;
        }
    }
}

void StationSynchronizer::add_section(NLSection const* section) {
    groups.emplace_back(section);
}

void StationSynchronizer::link_groups() {
    Groups new_groups;
    auto& groups = this->groups;
    auto const group_count = groups.size();
    for (std::size_t group_index = 0; group_index != group_count; ++group_index) {
        auto* const group = groups.data() + group_index;
        if (group->entries.empty()) {
            continue;
        }
        auto const* const section = group->entries.front().section;
        auto const& synchronized_stations = section->settings.synchronized_stations;
        for (auto const* station = synchronized_stations.data(); station != synchronized_stations.data() + synchronized_stations.size(); ++station) {
            for (std::size_t other_index = 0; other_index != group_count; ++other_index) {
                if (other_index == group_index) {
                    continue;
                }
                auto const& other_group = groups[other_index];
                if (other_group.entries.empty()) {
                    continue;
                }
                auto const* const other_section = other_group.entries.front().section;
                if (*station != static_cast<std::uint32_t>(other_section->station_id.value)) {
                    continue;
                }
                auto const& other_stations = other_section->settings.synchronized_stations;
                auto const station_index = static_cast<std::uint32_t>(section->station_id.value);
                if (std::find(other_stations.begin(), other_stations.end(), station_index) != other_stations.end()) {
                    group->entries.emplace_back(other_section);
                    continue;
                }
                StationSynchronizerGroup temporary(other_section);
                temporary.sections.emplace_back(section);
                new_groups.push_back(temporary);
            }
        }
    }
    merge_equal_groups(groups);
    for (auto index = groups.size(); index != 0; --index) {
        if (groups[index - 1].entries.size() == 1) {
            groups.erase(groups.begin() + (index - 1));
        }
    }
    for (auto& group : groups) {
        for (auto const& entry : group.entries) {
            group.sections.emplace_back(entry.section);
        }
    }
    merge_new_groups(new_groups);
    groups.insert(groups.end(), new_groups.begin(), new_groups.end());
}
}
