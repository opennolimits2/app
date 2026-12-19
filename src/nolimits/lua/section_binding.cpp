#include "nolimits/lua/section_binding.hpp"

#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/lua/simulation_mutex.hpp"
#include "nolimits/lua/train_binding.hpp"
#include "nolimits/section_node_state.hpp"

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>

namespace nolimits::lua {

namespace {

std::map<std::string, SectionNodeKey> const brake_keys = {
    {"off", SectionNodeKey::brake_off},
    {"on", SectionNodeKey::brake_on},
    {"trim", SectionNodeKey::brake_trim},
};

std::map<std::string, SectionNodeKey> const transport_keys = {
    {"off", SectionNodeKey::transport_off},
    {"standard_forward", SectionNodeKey::transport_standard_forward},
    {"standard_backward", SectionNodeKey::transport_standard_backward},
    {"standard_forward_depending_on_brake", SectionNodeKey::transport_standard_forward_depending_on_brake},
    {"standard_backward_depending_on_brake", SectionNodeKey::transport_standard_backward_depending_on_brake},
    {"launch_forward", SectionNodeKey::transport_launch_forward},
    {"launch_backward", SectionNodeKey::transport_launch_backward},
};

std::map<std::string, SectionNodeKey> const lift_keys = {
    {"forward", SectionNodeKey::lift_forward},
    {"backward", SectionNodeKey::lift_backward},
    {"off", SectionNodeKey::lift_off},
    {"forward_idle", SectionNodeKey::lift_forward_idle},
};

template <SectionNodeKey key>
bool is_set(Section const& section) {
    return section.read_state(key, 0) != 0;
}

template <SectionNodeKey key>
void perform(Section const& section) {
    section.write_state(key);
}

template <auto& keys>
void select(Section const& section, std::string const& value) {
    auto const entry = keys.find(value);
    if (entry == keys.end()) {
        throw sol::error("Unknown value '" + value + "'");
    }
    section.write_state(entry->second);
}

bool is_train_on_section(Section const& section) {
    return section.read_state(SectionNodeKey::train_on_section_index, -1) != -1;
}

std::optional<Train> train_on_section(Section const& section) {
    auto const index = section.read_state(SectionNodeKey::train_on_section_index, -1);
    if (index == -1) {
        return std::nullopt;
    }
    return Train{.coaster = section.coaster, .index = index};
}

}

void Section::write_state(SectionNodeKey key) const {
    std::lock_guard const lock(simulation_mutex());
    if (coaster->block_system != nullptr) {
        coaster->block_system->set_section_node_state(identifier, key, 0);
    }
}

std::int32_t Section::read_state(SectionNodeKey key, std::int32_t fallback) const {
    std::lock_guard const lock(simulation_mutex());
    if (coaster->block_system == nullptr) {
        return fallback;
    }
    SectionNodeValue value;
    value.integer = fallback;
    coaster->block_system->section_node_state(identifier, key, &value);
    return value.integer;
}

void bind_section(sol::table types) {
    types.new_usertype<Section>(
        "section", sol::no_constructor,
        "brakes", sol::writeonly_property(&select<brake_keys>),
        "transports", sol::writeonly_property(&select<transport_keys>),
        "lift", sol::writeonly_property(&select<lift_keys>),
        "is_station", sol::readonly_property(&is_set<SectionNodeKey::is_station>),
        "is_station_waiting_for_clear_block", sol::readonly_property(&is_set<SectionNodeKey::station_is_waiting_for_clear_block>),
        "is_station_waiting_for_advance", sol::readonly_property(&is_set<SectionNodeKey::station_is_waiting_for_advance>),
        "is_train_on_section", sol::readonly_property(&is_train_on_section),
        "is_train_behind_lift_trigger", sol::readonly_property(&is_set<SectionNodeKey::is_train_behind_lift_trigger>),
        "is_train_before_brake_trigger", sol::readonly_property(&is_set<SectionNodeKey::is_train_before_brake_trigger>),
        "is_train_behind_brake_trigger", sol::readonly_property(&is_set<SectionNodeKey::is_train_behind_brake_trigger>),
        "is_train_before_center_of_section", sol::readonly_property(&is_set<SectionNodeKey::is_train_before_section_center>),
        "is_train_behind_center_of_section", sol::readonly_property(&is_set<SectionNodeKey::is_train_behind_section_center>),
        "train_on_section", sol::readonly_property(&train_on_section),
        "set_station_next_block_clear", &perform<SectionNodeKey::station_set_next_block_clear>,
        "set_station_next_block_occupied", &perform<SectionNodeKey::station_set_next_block_occupied>,
        "set_station_leaving", &perform<SectionNodeKey::station_leaving>,
        "set_station_entering", &perform<SectionNodeKey::station_entering>);
}

}
