#pragma once

#include "engine/controller_action_state.hpp"
#include "engine/controller_state.hpp"
#include "engine/file_path.hpp"
#include "engine/flags.hpp"
#include "nolimits/main_menu_controller_input.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct MainMenuHolder;

enum class SharedActionBit {
    action_menu = 1u << 0,
    controller_mapping = 1u << 1,
    cursor_toggle = 1u << 2,
    recenter = 1u << 3,
};

enum class ControllerAction {
    none,
    action_menu,
    action,
    next_car,
    next_train,
    next_seat,
    change_view_type,
    change_view_mode,
    fly_up,
    fly_down,
    movement_axes,
    look_axes,
    recenter,
    cursor_toggle,
    controller_mapping,
    menu_cancel,
    menu_accept,
    menu_option,
    menu_previous,
    menu_next,
    menu_up,
    menu_down,
    menu_left,
    menu_right,
};

enum class InputPointerMode {
    inactive,
    play,
    gui,
};

enum class PlayActionBit {
    next_car = 1u << 0,
    next_seat = 1u << 1,
    next_train = 1u << 2,
    change_view_type = 1u << 3,
    change_view_mode = 1u << 4,
    action = 1u << 5,
    fly_down = 1u << 6,
    fly_up = 1u << 7,
    movement_axes = 1u << 8,
    look_axes = 1u << 9,
};
}

template <>
inline constexpr bool is_flag_enum<nolimits::SharedActionBit> = true;
template <>
inline constexpr bool is_flag_enum<nolimits::PlayActionBit> = true;

namespace nolimits {

struct ActionGlyphs {
    std::array<engine::FilePath, 3> light;
    std::array<engine::FilePath, 3> dark;
};

struct PlayActionState {
    std::array<float, 8> axes{};
    PlayActionBit action_bits = {};
    PlayActionBit previous_action_bits = {};
    SharedActionBit shared_action_bits = {};
    SharedActionBit previous_shared_action_bits = {};
};

struct InputActivity {
    std::array<ActionGlyphs, 24> action_glyphs;
    InputPointerMode pointer_mode = InputPointerMode::inactive;
    PlayActionState play_actions;
    engine::ControllerActionState gui_actions;
    engine::ControllerState controller_state;
    std::uint32_t last_input_milliseconds = 0;
    std::uint32_t last_activity_milliseconds = 0;
    std::int32_t controller_index = -1;
    bool update_pending = false;

    void reset();
    void poll_controller_input();
    void update(std::uint32_t time, MainMenuHolder* menu);
    bool read_controller(bool& has_state);
    void map_controller_buttons();
};

}
