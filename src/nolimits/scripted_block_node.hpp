#pragma once

#include "nolimits/block_system.hpp"
#include "nolimits/section_node_state.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/track_trigger.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <string>

namespace nolimits {
struct BlockNode;

struct ScriptedBlockNode : BlockNode {
    ScriptedBlockNode(NLSection* new_section, CustomTrack const* new_custom_track, NLSpecialTrack const* new_special_track, NLCoaster* new_coaster,
                        bool new_has_block);
    ~ScriptedBlockNode() override;
    void describe_state(std::string* text, LampState* lamp_state) const override;
    void activate(BlockMode new_mode) override;
    void set_mode(BlockMode new_mode) override;
    bool apply_control(std::int32_t control, std::uint32_t value) override;
    void register_scripted_state(std::int32_t scripted_state, char const* name, LampState lamp_state) override;
    void set_scripted_state(std::int32_t scripted_state) override;
    std::int32_t scripted_state() const override;
    bool is_scripted() const override;
    bool supports_manual_advance_forward() const override;
    bool supports_manual_advance_backward() override;
    bool control_state(std::int32_t control) override;

    std::map<std::int32_t, ScriptedState> scripted_states;
    std::int32_t current_scripted_state = 0;
    bool first_control_flag = false;
    bool advance_forward_flag = false;
    bool second_control_flag = false;
    bool advance_backward_flag = false;
};
}
