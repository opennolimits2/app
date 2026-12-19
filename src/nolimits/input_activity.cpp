#include "nolimits/input_activity.hpp"

#include "engine/gui/gui_initialization.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_menu_holder.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_frame.hpp"
#include "nolimits/script_camera.hpp"
#include "engine/renderer.hpp"
#include "nolimits/settings.hpp"
#include "engine/file_path.hpp"
#include "engine/system.hpp"
#include "engine/abstract_input.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <utility>

namespace nolimits {

namespace {
constexpr std::int32_t NO_CONTROLLER = -1;
constexpr float SECONDS_PER_MILLISECOND = 0.001f;
constexpr std::uint16_t connected_button_mask = 0x1;
constexpr std::uint16_t main_menu_recenter_flag = 0x40;

struct ButtonMapping {
    std::uint16_t button = 0;
    std::uint16_t action = 0;
};

struct PlayActionMapping {
    std::uint16_t button = 0;
    PlayActionBit action = {};
};

struct SharedActionMapping {
    std::uint16_t button = 0;
    SharedActionBit action = {};
};

constexpr std::array PLAY_BUTTON_MAPPINGS = {
    PlayActionMapping{.button = 1u << 0, .action = PlayActionBit::action},
    PlayActionMapping{.button = 1u << 2, .action = PlayActionBit::fly_up},
    PlayActionMapping{.button = 1u << 3, .action = PlayActionBit::fly_down},
    PlayActionMapping{.button = 1u << 5, .action = PlayActionBit::change_view_type},
    PlayActionMapping{.button = 1u << 4, .action = PlayActionBit::change_view_mode},
    PlayActionMapping{.button = 1u << 6, .action = PlayActionBit::next_seat},
    PlayActionMapping{.button = 1u << 9, .action = PlayActionBit::next_car},
    PlayActionMapping{.button = 1u << 7, .action = PlayActionBit::next_train},
};

constexpr std::array PLAY_TRIGGER_MAPPINGS = {
    PlayActionMapping{.button = 1u << 1, .action = PlayActionBit::movement_axes},
    PlayActionMapping{.button = 1u << 3, .action = PlayActionBit::look_axes},
};

constexpr std::array FLAG_BUTTON_MAPPINGS = {
    SharedActionMapping{.button = 1u << 12, .action = SharedActionBit::cursor_toggle},
    SharedActionMapping{.button = 1u << 11, .action = SharedActionBit::controller_mapping},
    SharedActionMapping{.button = 1u << 10, .action = SharedActionBit::action_menu},
};

constexpr std::array RECENTER_BUTTON_MAPPINGS = {
    SharedActionMapping{.button = 1u << 13, .action = SharedActionBit::recenter},
};

constexpr std::array GUI_BUTTON_MAPPINGS = {
    ButtonMapping{.button = 1u << 2, .action = 0x20},   ButtonMapping{.button = 1u << 3, .action = 0x40},
    ButtonMapping{.button = 1u << 1, .action = 0x80},   ButtonMapping{.button = 1u << 4, .action = 0x100},
    ButtonMapping{.button = 1u << 5, .action = 0x200},  ButtonMapping{.button = 1u << 6, .action = 0x400},
    ButtonMapping{.button = 1u << 7, .action = 0x800},  ButtonMapping{.button = 1u << 8, .action = 0x1000},
    ButtonMapping{.button = 1u << 9, .action = 0x2000},
};

constexpr std::array GUI_TRIGGER_MAPPINGS = {
    ButtonMapping{.button = 1u << 1, .action = 0x2},
    ButtonMapping{.button = 1u << 3, .action = 0x8},
    ButtonMapping{.button = 1u << 2, .action = 0x4},
    ButtonMapping{.button = 1u << 4, .action = 0x10},
};

template <typename Bits, typename Mapping, std::size_t count>
void apply_mappings(Bits& bits, std::uint16_t buttons, std::array<Mapping, count> const& mappings) {
    for (auto const& mapping : mappings) {
        if ((buttons & mapping.button) != 0) {
            bits = static_cast<Bits>(bits | mapping.action);
        }
    }
}

void copy_axes(std::array<float, 8>& destination, engine::ControllerAxes const& axes) {
    destination = {axes.left_stick.x,  axes.left_stick.y,  axes.left_stick.length,  axes.left_stick.angle,
                   axes.right_stick.x, axes.right_stick.y, axes.right_stick.length, axes.right_stick.angle};
}

}

void InputActivity::map_controller_buttons() {
    auto const& state = controller_state;
    auto& play = play_actions;
    auto const mode = pointer_mode;
    auto const buttons = state.button_masks[2];
    if (mode == InputPointerMode::play) {
        apply_mappings(play.action_bits, buttons, PLAY_BUTTON_MAPPINGS);
        apply_mappings(play.action_bits, state.button_masks[0], PLAY_TRIGGER_MAPPINGS);
        copy_axes(play.axes, state.axes);
    }
    if (mode == InputPointerMode::play || mode == InputPointerMode::gui) {
        apply_mappings(play.shared_action_bits, buttons, FLAG_BUTTON_MAPPINGS);
    }
    apply_mappings(play.shared_action_bits, buttons, RECENTER_BUTTON_MAPPINGS);
    if (mode == InputPointerMode::play) {
        return;
    }
    auto& gui = gui_actions;
    apply_mappings(gui.action_bits, buttons, GUI_BUTTON_MAPPINGS);
    apply_mappings(gui.action_bits, state.button_masks[0], GUI_TRIGGER_MAPPINGS);
    copy_axes(gui.axes, state.axes);
}

bool InputActivity::read_controller(bool& has_state) {
    has_state = false;
    auto* const input = engine::Renderer::instance()->controller_input.get();
    if (input == nullptr) {
        return false;
    }
    auto const index = input->active_controller_index();
    controller_index = index;
    if (index == NO_CONTROLLER) {
        return false;
    }
    if (!input->read_state(index, &controller_state)) {
        controller_index = NO_CONTROLLER;
        return false;
    }
    has_state = true;
    return (controller_state.button_masks[0] & connected_button_mask) != 0;
}

InputActivity* input_activity() {
    static InputActivity activity;
    return &activity;
}

void InputActivity::reset() {
    auto const now = static_cast<std::uint32_t>(engine::System::milliseconds());
    last_activity_milliseconds = now;
    last_input_milliseconds = now;
}

void InputActivity::poll_controller_input() {
    auto const now = static_cast<std::uint32_t>(engine::System::milliseconds());
    auto const elapsed = now - last_input_milliseconds;
    if (elapsed == 0) {
        return;
    }
    last_input_milliseconds = now;
    update_pending = true;
    auto& play = play_actions;
    auto& gui = gui_actions;
    auto& active = controller_input_active;
    if (active) {
        play.shared_action_bits = {};
        play.action_bits = {};
        play.axes = {};
        gui.action_bits = 0;
        gui.axes = {};
    }
    auto has_state = false;
    auto const connected = read_controller(has_state);
    if (active != connected) {
        active = connected;
        engine::gui::head_mounted_gui_input_active = connected;
        if (!connected) {
            play.axes = {};
            play.action_bits = {};
            play.previous_action_bits = {};
            play.shared_action_bits = {};
            play.previous_shared_action_bits = {};
            gui.reset();
        }
    }
    if (connected) {
        if (has_state) {
            map_controller_buttons();
        }
        if (auto* const current_play = Play::instance();
            pointer_mode == InputPointerMode::play && application_state() == ApplicationState::play && current_play != nullptr) {
            current_play->apply_controller_motion(static_cast<float>(elapsed) * SECONDS_PER_MILLISECOND, &play);
        }
    }
    play.previous_action_bits = play.action_bits;
}

void poll_input_activity() {
    input_activity()->poll_controller_input();
}

void InputActivity::update(std::uint32_t time, MainMenuHolder* menu) {
    if (!update_pending || last_activity_milliseconds == time) {
        return;
    }
    update_pending = false;
    auto menu_active = false;
    if (menu != nullptr && !attraction_mode()) {
        menu->update(time);
        menu_active = main_menu_holder_active(menu);
    }
    auto const previous = last_activity_milliseconds;
    last_activity_milliseconds = time;
    if (!menu_active && !controller_input_active) {
        return;
    }
    auto const seconds = static_cast<float>(time - previous) * SECONDS_PER_MILLISECOND;
    if (gui_mouse_captured() && pointer_mode != InputPointerMode::play) {
        auto actions = gui_actions;
        gui_actions.previous_action_bits = gui_actions.action_bits;
        auto const sensitivity = mutable_settings()->controller_sensitivity_factor();
        if (gui_controller_navigation(&actions, time, seconds, sensitivity)) {
            return;
        }
    }
    if (menu_active) {
        auto const* const input = main_menu_holder_controller_input(menu);
        if ((input->flags & main_menu_recenter_flag) != 0) {
            Main::instance()->reset_head_mounted_view();
        }
        auto* const current_play = Play::instance();
        if (application_state() != ApplicationState::play || current_play == nullptr) {
            return;
        }
        current_play->apply_head_mounted_menu_input(input, seconds);
        return;
    }
    auto actions = play_actions;
    play_actions.previous_shared_action_bits = play_actions.shared_action_bits;
    if (has_flag(actions.shared_action_bits, SharedActionBit::recenter) && !has_flag(actions.previous_shared_action_bits, SharedActionBit::recenter)) {
        Main::instance()->reset_head_mounted_view();
    }
    auto* const current_play = Play::instance();
    if (application_state() != ApplicationState::play || current_play == nullptr) {
        return;
    }
    current_play->apply_controller_actions(&actions);
}

namespace {
void assign_controller_glyph(ActionGlyph& glyph, bool dark, char const* light_path, char const* dark_path, char const* text) {
    engine::FilePath path(dark ? light_path : dark_path);
    glyph.path.assign_moved(path);
    glyph.text.assign(text);
}

constexpr std::array<ControllerButton, 23> CONTROLLER_BUTTONS_BY_ACTION = {
    ControllerButton::start,          ControllerButton::x,                ControllerButton::dpad_down,        ControllerButton::dpad_right,
    ControllerButton::dpad_left,      ControllerButton::right_bumper,     ControllerButton::left_bumper,      ControllerButton::a,
    ControllerButton::b,              ControllerButton::left_stick,       ControllerButton::right_stick,      ControllerButton::right_stick_click,
    ControllerButton::left_stick_click, ControllerButton::select_back,    ControllerButton::b,                ControllerButton::a,
    ControllerButton::y,              ControllerButton::left_bumper,      ControllerButton::right_bumper,     ControllerButton::dpad_up,
    ControllerButton::dpad_down,      ControllerButton::dpad_left,        ControllerButton::dpad_right,
};
}

ActionGlyph action_glyph([[maybe_unused]] InputActivity* activity, ControllerAction action, bool dark) {
    ActionGlyph result;
    auto* const renderer = engine::Renderer::instance();
    if (renderer == nullptr || renderer->controller_input == nullptr) {
        return result;
    }
    auto const index = static_cast<std::uint32_t>(action) - 1;
    auto glyph = controller_action_glyph(nullptr, index < CONTROLLER_BUTTONS_BY_ACTION.size() ? CONTROLLER_BUTTONS_BY_ACTION[index] : ControllerButton::none, dark);
    result.path = std::move(glyph.path);
    result.text = std::move(glyph.text);
    return result;
}

ActionGlyph controller_action_glyph(void const*, ControllerButton button, bool dark) {
    ActionGlyph glyph;
    switch (button) {
    case ControllerButton::select_back:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/xbox_button_select_md.png", "base:data/graphics/controller/dark/xbox_button_select_md.png", "Select/Back Button");
        break;
    case ControllerButton::a:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/shared_color_button_a_md.png", "base:data/graphics/controller/light/shared_color_button_a_md.png", "A Button");
        break;
    case ControllerButton::b:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/shared_color_button_b_md.png", "base:data/graphics/controller/light/shared_color_button_b_md.png", "B Button");
        break;
    case ControllerButton::x:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/shared_color_button_x_md.png", "base:data/graphics/controller/light/shared_color_button_x_md.png", "X Button");
        break;
    case ControllerButton::y:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/shared_color_button_y_md.png", "base:data/graphics/controller/light/shared_color_button_y_md.png", "Y Button");
        break;
    case ControllerButton::left_bumper:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/xbox_lb_md.png", "base:data/graphics/controller/dark/xbox_lb_md.png", "Left Bumper Button");
        break;
    case ControllerButton::right_bumper:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/xbox_rb_md.png", "base:data/graphics/controller/dark/xbox_rb_md.png", "Right Bumper Button");
        break;
    case ControllerButton::start:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/xbox_button_start_md.png", "base:data/graphics/controller/dark/xbox_button_start_md.png", "Start Button");
        break;
    case ControllerButton::dpad_left:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/shared_dpad_left_md.png", "base:data/graphics/controller/dark/shared_dpad_left_md.png", "D-Pad Left");
        break;
    case ControllerButton::dpad_right:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/shared_dpad_right_md.png", "base:data/graphics/controller/dark/shared_dpad_right_md.png", "D-Pad Right");
        break;
    case ControllerButton::dpad_down:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/shared_dpad_down_md.png", "base:data/graphics/controller/dark/shared_dpad_down_md.png", "D-Pad Down");
        break;
    case ControllerButton::dpad_up:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/shared_dpad_up_md.png", "base:data/graphics/controller/dark/shared_dpad_up_md.png", "D-Pad Up");
        break;
    case ControllerButton::left_stick_click:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/shared_lstick_click_md.png", "base:data/graphics/controller/dark/shared_lstick_click_md.png", "Left Stick Thumb Button");
        break;
    case ControllerButton::right_stick_click:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/shared_rstick_click_md.png", "base:data/graphics/controller/dark/shared_rstick_click_md.png", "Right Stick Thumb Button");
        break;
    case ControllerButton::left_stick:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/shared_lstick_md.png", "base:data/graphics/controller/dark/shared_lstick_md.png", "Left Stick");
        break;
    case ControllerButton::right_stick:
        assign_controller_glyph(glyph, dark, "base:data/graphics/controller/light/shared_lstick_md.png", "base:data/graphics/controller/dark/shared_lstick_md.png", "Right Stick");
        break;
    default:
        break;
    }
    return glyph;
}

void set_controller_vibration(float first_motor, float second_motor) {
    auto* const renderer = engine::Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    if (auto* const input = renderer->controller_input.get(); input != nullptr) {
        input->set_vibration(first_motor, second_motor);
    }
}
}
