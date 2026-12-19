#include "nolimits/scripted_block_node.hpp"

#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
ScriptedBlockNode::~ScriptedBlockNode() = default;

void ScriptedBlockNode::set_mode(BlockMode new_mode) {
    auto previous_mode = mode;
    mode = new_mode;
    if (new_mode != BlockMode::full_manual && previous_mode == BlockMode::full_manual) {
        state = BlockState::scripted;
    }
}

void ScriptedBlockNode::set_scripted_state(std::int32_t scripted_state) {
    current_scripted_state = scripted_state;
}

std::int32_t ScriptedBlockNode::scripted_state() const {
    return current_scripted_state;
}

void ScriptedBlockNode::describe_state(std::string* text, LampState* lamp_state) const {
    if (state != BlockState::scripted) {
        BlockNode::describe_state(text, lamp_state);
        return;
    }
    auto const found = scripted_states.find(current_scripted_state);
    if (found == scripted_states.end()) {
        if (text != nullptr) {
            text->clear();
        }
        *lamp_state = LampState::off;
        return;
    }
    if (text != nullptr) {
        *text = found->second.name;
    }
    *lamp_state = found->second.lamp_state;
}

bool ScriptedBlockNode::is_scripted() const {
    return true;
}

void ScriptedBlockNode::activate(BlockMode new_mode) {
    current_scripted_state = 0;
    scripted_states.clear();
    mode = new_mode;
    state = new_mode == BlockMode::full_manual ? BlockState::full_manual_mode : BlockState::scripted;
}

bool ScriptedBlockNode::supports_manual_advance_forward() const {
    return true;
}

bool ScriptedBlockNode::supports_manual_advance_backward() {
    return true;
}

bool ScriptedBlockNode::control_state(std::int32_t control) {
    auto const manual = mode == BlockMode::manual;
    switch (static_cast<BlockControl>(control)) {
    case BlockControl::available_first:
        return first_control_flag;
    case BlockControl::advance_forward_possible:
        return manual && advance_forward_flag;
    case BlockControl::advance_forward:
        if (section == nullptr || !manual || !advance_forward_flag) {
            return false;
        }
        coaster->request_advance_forward(section->station_id.value);
        return true;
    case BlockControl::available_second:
        return second_control_flag;
    case BlockControl::advance_backward_possible:
        return manual && advance_backward_flag;
    case BlockControl::advance_backward:
        if (section == nullptr || !manual || !advance_backward_flag) {
            return false;
        }
        coaster->request_advance_backward(section->station_id.value);
        return true;
    default:
        return false;
    }
}

bool ScriptedBlockNode::apply_control(std::int32_t control, std::uint32_t value) {
    switch (static_cast<BlockNodeStateKey>(control)) {
    case BlockNodeStateKey::advance_forward_visible:
        first_control_flag = value != 0;
        return true;
    case BlockNodeStateKey::advance_backward_visible:
        second_control_flag = value != 0;
        return true;
    case BlockNodeStateKey::advance_forward_enabled:
        advance_forward_flag = value != 0;
        return true;
    case BlockNodeStateKey::advance_backward_enabled:
        advance_backward_flag = value != 0;
        return true;
    case BlockNodeStateKey::reports_multiple_trains:
        if (section == nullptr) {
            return false;
        }
        reports_multiple_trains = value != 0;
        return true;
    case BlockNodeStateKey::combined_advance:
        return advance_controls(static_cast<CombinedAdvance>(value));
    default:
        return false;
    }
}

void ScriptedBlockNode::register_scripted_state(std::int32_t scripted_state, char const* name, LampState lamp_state) {
    auto& registered = scripted_states[scripted_state];
    registered.name.assign(name);
    registered.lamp_state = lamp_state;
}

ScriptedBlockNode::ScriptedBlockNode(NLSection* new_section, CustomTrack const* new_custom_track, NLSpecialTrack const* new_special_track,
                                         NLCoaster* new_coaster, bool new_has_block)
    : BlockNode(new_section, new_custom_track, new_special_track, new_coaster) {
    has_block = new_has_block;
}
}
