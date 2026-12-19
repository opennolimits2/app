#include "nolimits/shuttle_station_block_node.hpp"

#include "engine/allege.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/device.hpp"
#include "nolimits/lift_device.hpp"
#include "nolimits/section.hpp"
#include "nolimits/shuttle_block_node.hpp"
#include "nolimits/shuttle_section_entry.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/station.hpp"
#include "nolimits/track_handle.hpp"
#include "nolimits/track_range.hpp"
#include "nolimits/track_segmentation.hpp"
#include "nolimits/train.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
ShuttleStationBlockNode::~ShuttleStationBlockNode() = default;

StationStateMachine const* ShuttleStationBlockNode::station() const {
    return &state_machine;
}

void ShuttleStationBlockNode::activate(BlockMode new_mode) {
    mode = new_mode;
    state_machine.detect_flyer_cars();
    auto const* entry = section->most_overlapping_train;
    if (entry != nullptr) {
        state = BlockState::station;
        train = entry->train;
        state_machine.start_with_train(entry);
        return;
    }
    state_machine.reset_and_leave_synchronizer();
    train = nullptr;
    state = BlockState::offline;
}

void ShuttleStationBlockNode::deactivate() {
    mode = BlockMode::off;
    train = nullptr;
}

void ShuttleStationBlockNode::reset_ranges(double) {
    ranges.clear();
    extendable_ranges.clear();
    end_position.track.base_track = nullptr;
    error_text.clear();
    auto const& range = section->range;
    add_track_range(ranges, range);
    end_position.assign(range.range_end, range.track);
}

ShuttleStationBlockNode::ShuttleStationBlockNode(NLSection* new_section, CustomTrack const* new_custom_track,
                                                     NLSpecialTrack const* new_special_track, NLCoaster* new_coaster)
    : ShuttleBlockNode(new_section, new_custom_track, new_special_track, new_coaster), state_machine(new_section) {
    state_machine.force_fallback_centering = true;
}

void ShuttleStationBlockNode::assign_if_empty(std::string& text, char const* message) {
    if (text.empty()) {
        text.assign(message);
    }
}

bool ShuttleStationBlockNode::contains_section(std::vector<ShuttleSectionEntry> const& entries, NLSection const* candidate) {
    for (auto const& entry : entries) {
        if (entry.section == candidate) {
            return true;
        }
    }
    return false;
}

void ShuttleStationBlockNode::mark_last_boundary(std::vector<ShuttleSectionEntry>& entries) {
    auto const count = static_cast<std::int32_t>(entries.size());
    for (std::int32_t index = count - 1; index >= 0; --index) {
        auto& entry = entries[index];
        auto const type = entry.section->settings.type;
        if (type == SectionType::brake) {
            if (entry.section->settings.transport_enabled) {
                entry.marked = true;
                return;
            }
            continue;
        }
        if (type == SectionType::lift || type == SectionType::transport) {
            entry.marked = true;
            return;
        }
    }
}

void ShuttleStationBlockNode::check_lift_positions(std::vector<ShuttleSectionEntry>& entries) {
    auto const count = static_cast<std::int32_t>(entries.size());
    auto previous_section_seen = false;
    for (std::int32_t index = count - 1; index >= 0; --index) {
        auto const& entry = entries[index];
        auto const type = entry.section->settings.type;
        if (type == SectionType::track) {
            continue;
        }
        if (type == SectionType::lift) {
            if (!previous_section_seen) {
                auto* const lift = entry.section->lift.get();
                if (lift != nullptr) {
                    lift->train_reversed = static_cast<bool>(entry.follows_station ^ 1);
                }
            } else {
                assign_if_empty(error_text, "Lift sections on shuttle coasters must be first or last section");
            }
        }
        previous_section_seen = true;
    }
}

bool ShuttleStationBlockNode::add_section(std::vector<ShuttleSectionEntry>& target, NLSection* section, bool first_of_chain,
                                            bool follows_station) {
    auto& text = error_text;
    if (section->settings.type == SectionType::station) {
        assign_if_empty(text, "Shuttle Coaster must not have multiple stations in a series of sections");
        return false;
    }
    if (this->section == section || contains_section(following_entries, section) ||
        contains_section(preceding_entries, section)) {
        assign_if_empty(text, "Shuttle Coaster must not have closed loop of track");
        return false;
    }
    auto const count = target.size();
    ASSERT(count < std::size_t(INT32_MAX - 1));
    target.emplace_back(section, static_cast<std::int32_t>(count), follows_station, first_of_chain);
    add_track_range(extension_ranges, section->range);
    return true;
}

void ShuttleStationBlockNode::extend_from_section(std::int32_t track_index, std::int32_t section_index) {
    collect_following_sections(track_index, section_index);
    collect_preceding_sections(track_index, section_index);
    mark_last_boundary(following_entries);
    mark_last_boundary(preceding_entries);
    check_lift_positions(following_entries);
    check_lift_positions(preceding_entries);
}

bool ShuttleStationBlockNode::add_following_section(NLSection* section, bool first_of_chain) {
    return add_section(following_entries, section, first_of_chain, true);
}

bool ShuttleStationBlockNode::add_preceding_section(NLSection* section, bool first_of_chain) {
    return add_section(preceding_entries, section, first_of_chain, false);
}

void ShuttleStationBlockNode::collect_following_sections(std::int32_t track_index, std::int32_t section_index) {
    auto first_of_chain = true;
    for (;;) {
        auto const& sections = coaster->track_at(static_cast<std::uint32_t>(track_index)).segmentation()->sections;
        auto const last_index = static_cast<std::int32_t>(sections.size()) - 1;
        if (section_index < last_index) {
            if (!add_following_section(sections[static_cast<std::size_t>(static_cast<std::int64_t>(section_index) + 1)], first_of_chain)) {
                return;
            }
            auto cursor = static_cast<std::int64_t>(section_index);
            auto const bound = static_cast<std::int64_t>(last_index) - 1;
            while (bound != cursor) {
                auto const added = add_following_section(sections[static_cast<std::size_t>(cursor + 2)], false);
                ++cursor;
                if (!added) {
                    return;
                }
            }
            first_of_chain = false;
        }
        track_index = coaster->next_track_index(track_index);
        if (track_index == -1) {
            return;
        }
        section_index = -1;
    }
}

void ShuttleStationBlockNode::collect_preceding_sections(std::int32_t track_index, std::int32_t section_index) {
    auto first_of_chain = true;
    for (;;) {
        auto const& sections = coaster->track_at(static_cast<std::uint32_t>(track_index)).segmentation()->sections;
        if (section_index == -1) {
            section_index = static_cast<std::int32_t>(sections.size());
        }
        if (section_index >= 1) {
            if (!add_preceding_section(sections[static_cast<std::size_t>(section_index) - 1], first_of_chain)) {
                return;
            }
            auto cursor = static_cast<std::int64_t>(section_index);
            while (static_cast<std::int32_t>(cursor) - 1 >= 1) {
                auto const added = add_preceding_section(sections[static_cast<std::size_t>(cursor - 2)], false);
                --cursor;
                if (!added) {
                    return;
                }
            }
            first_of_chain = false;
        }
        track_index = coaster->previous_track_index(track_index);
        if (track_index == -1) {
            return;
        }
        section_index = -1;
    }
}

void ShuttleStationBlockNode::propagate_block_extension() {
    preceding_entries.clear();
    following_entries.clear();
    extended_block = this;
    if (custom_track != nullptr && custom_track->closed_circuit) {
        assign_if_empty(error_text, "Must not have closed circuit in shuttle mode");
        return;
    }
    auto const track_count = static_cast<std::uint32_t>(coaster->tracks.size());
    if (static_cast<std::int32_t>(track_count) < 1) {
        return;
    }
    for (std::uint64_t track_index = 0; track_index != track_count; ++track_index) {
        auto const& track = coaster->track_at(static_cast<std::uint32_t>(track_index));
        if (custom_track == nullptr || track.custom_track() != custom_track) {
            continue;
        }
        auto const& sections = track.segmentation()->sections;
        auto const section_count = static_cast<std::uint32_t>(sections.size());
        if (static_cast<std::int32_t>(section_count) < 1) {
            return;
        }
        for (std::uint64_t section_index = 0; section_index != section_count; ++section_index) {
            if (sections[section_index] == section) {
                extend_from_section(static_cast<std::int32_t>(track_index), static_cast<std::int32_t>(section_index));
                return;
            }
        }
        return;
    }
}

void ShuttleStationBlockNode::update_entries(std::vector<ShuttleSectionEntry>& entries, float time_step) {
    for (auto& entry : entries) {
        entry.update(time_step);
    }
}

void ShuttleStationBlockNode::set_mode(BlockMode new_mode) {
    auto const previous_mode = mode;
    mode = new_mode;
    if (new_mode != BlockMode::automatic || previous_mode != BlockMode::full_manual) {
        return;
    }
    auto const* const entry = section->most_overlapping_train;
    if (entry != nullptr) {
        train = entry->train;
        state = BlockState::station;
        state_machine.start_centering(entry, true);
    } else {
        train = nullptr;
        state = BlockState::offline;
    }
    for (auto& following : following_entries) {
        following.state = ShuttleEntryState::lift_parked;
        following.train = nullptr;
    }
    for (auto& preceding : preceding_entries) {
        preceding.state = ShuttleEntryState::lift_parked;
        preceding.train = nullptr;
    }
}
}
