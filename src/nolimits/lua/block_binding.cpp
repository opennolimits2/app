#include "nolimits/lua/block_binding.hpp"

#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/lua/section_binding.hpp"
#include "nolimits/lua/simulation_mutex.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace nolimits::lua {

BlockNode* Block::node() const {
    if (coaster->block_system == nullptr) {
        return nullptr;
    }
    return coaster->block_system->block_of_section(section);
}

BlockNode* Block::scripted_node() const {
    if (coaster->operating_mode != OperatingMode::scripted) {
        return nullptr;
    }
    auto* const found = node();
    return found != nullptr && found->has_block ? found : nullptr;
}

namespace {


std::map<std::string, LampState> const lamp_modes = {{"off", LampState::off}, {"on", LampState::lit}, {"flashing", LampState::blinking}};

std::vector<std::string>& state_names() {
    static auto* const names = new std::vector<std::string>;
    return *names;
}

std::int32_t state_number(std::string const& name) {
    auto& names = state_names();
    auto const entry = std::find(names.begin(), names.end(), name);
    if (entry != names.end()) {
        return static_cast<std::int32_t>(entry - names.begin());
    }
    names.push_back(name);
    return static_cast<std::int32_t>(names.size() - 1);
}

void register_state(Block const& block, std::string const& name, std::string const& label, std::string const& lamp) {
    auto const lamp_mode = lamp_modes.find(lamp);
    if (lamp_mode == lamp_modes.end()) {
        throw sol::error("Unknown lamp mode '" + lamp + "'");
    }
    std::lock_guard const lock(simulation_mutex());
    if (auto* const node = block.scripted_node(); node != nullptr) {
        node->register_scripted_state(state_number(name), label.c_str(), lamp_mode->second);
    }
}

std::optional<std::string> state(Block const& block) {
    std::lock_guard const lock(simulation_mutex());
    auto* const node = block.scripted_node();
    if (node == nullptr) {
        return std::nullopt;
    }
    auto const number = node->scripted_state();
    if (number < 0 || number >= static_cast<std::int32_t>(state_names().size())) {
        return std::nullopt;
    }
    return state_names()[static_cast<std::size_t>(number)];
}

void set_state(Block const& block, std::string const& name) {
    std::lock_guard const lock(simulation_mutex());
    if (auto* const node = block.scripted_node(); node != nullptr) {
        node->set_scripted_state(state_number(name));
    }
}

std::int32_t train_count(Block const& block) {
    std::lock_guard const lock(simulation_mutex());
    auto const* const node = block.node();
    return node != nullptr ? node->train_count : 0;
}

Section section(Block const& block) {
    return {.coaster = block.coaster, .identifier = block.section};
}

template <BlockNodeStateKey key>
void set_node_flag(Block const& block, bool value) {
    std::lock_guard const lock(simulation_mutex());
    if (auto* const node = block.node(); node != nullptr) {
        node->apply_control(static_cast<std::int32_t>(key), value ? 1 : 0);
    }
}

}

void bind_block(sol::table types) {
    types.new_usertype<Block>(
        "block", sol::no_constructor,
        "register_state", &register_state,
        "state", sol::property(&state, &set_state),
        "train_count", sol::readonly_property(&train_count),
        "section", sol::readonly_property(&section),
        "advance_forward_visible", sol::writeonly_property(&set_node_flag<BlockNodeStateKey::advance_forward_visible>),
        "advance_backward_visible", sol::writeonly_property(&set_node_flag<BlockNodeStateKey::advance_backward_visible>),
        "advance_forward_enabled", sol::writeonly_property(&set_node_flag<BlockNodeStateKey::advance_forward_enabled>),
        "advance_backward_enabled", sol::writeonly_property(&set_node_flag<BlockNodeStateKey::advance_backward_enabled>));
}

}
