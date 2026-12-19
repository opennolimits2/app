#pragma once

#include "nolimits/block_system.hpp"
#include "nolimits/section_node_state.hpp"
#include "nolimits/shuttle_block_node.hpp"
#include "nolimits/shuttle_section_entry.hpp"
#include "nolimits/station.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/track_range.hpp"
#include "nolimits/track_trigger.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
struct ShuttleStationBlockNode : ShuttleBlockNode {
    ShuttleStationBlockNode(NLSection* new_section, CustomTrack const* new_custom_track, NLSpecialTrack const* new_special_track,
                              NLCoaster* new_coaster);
    ~ShuttleStationBlockNode() override;
    void activate(BlockMode new_mode) override;
    void update(float time_step) override;
    void set_mode(BlockMode new_mode) override;
    void deactivate() override;
    StationStateMachine const* station() const override;
    void reset_ranges(double first_train_length) override;
    void propagate_block_extension() override;

    std::vector<ShuttleSectionEntry> following_entries;
    std::vector<ShuttleSectionEntry> preceding_entries;
    StationStateMachine state_machine;
    NLTrain* train = nullptr;
    std::int32_t remaining_pass_throughs = 0;
    ShuttlePassDirection pass_direction = ShuttlePassDirection::none;
    ShuttlePassDirection previous_pass_direction = ShuttlePassDirection::none;

    void collect_following_sections(std::int32_t track_index, std::int32_t section_index);
    void collect_preceding_sections(std::int32_t track_index, std::int32_t section_index);
    bool add_following_section(NLSection* section, bool first_of_chain);
    bool add_preceding_section(NLSection* section, bool first_of_chain);
    bool add_section(std::vector<ShuttleSectionEntry>& target, NLSection* section, bool first_of_chain, bool follows_station);
    void extend_from_section(std::int32_t track_index, std::int32_t section_index);

private:
    static void assign_if_empty(std::string& text, char const* message);
    static bool contains_section(std::vector<ShuttleSectionEntry> const& entries, NLSection const* candidate);
    static void mark_last_boundary(std::vector<ShuttleSectionEntry>& entries);
    void check_lift_positions(std::vector<ShuttleSectionEntry>& entries);
    static void activate_entries(std::vector<ShuttleSectionEntry>& entries, NLTrain* train, bool reverse);
    static void update_entries(std::vector<ShuttleSectionEntry>& entries, float time_step);
};
}
