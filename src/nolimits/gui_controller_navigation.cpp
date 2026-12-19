#include "engine/controller_action_state.hpp"
#include "engine/controller_state.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/main_application.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::gui {

namespace {

enum class StickRepeatState {
    idle,
    waiting_for_delay,
    repeating,
};

StickRepeatState stick_repeat_state = StickRepeatState::idle;
std::uint32_t stick_repeat_time = 0;
std::uint8_t double_click_pending = 0;
std::uint32_t double_click_time = 0;
constexpr std::uint32_t DOUBLE_CLICK_MILLISECONDS = 0x12b;
constexpr std::uint32_t REPEAT_INTERVAL_MILLISECONDS = 0x64;
constexpr std::uint32_t primary_bit = 0x20;
constexpr std::uint32_t secondary_bit = 0x80;
constexpr std::uint32_t left_stick_bit = 0x2;
constexpr std::uint32_t right_stick_bit = 0x8;
constexpr float STICK_SCROLL_RATE = 6000.0f;
constexpr float POINTER_SPEED_RATE = 800.0f;
constexpr std::int32_t SCROLL_DEAD_ZONE = 3;

struct RepeatedCommand {
    std::size_t repeat_index;
    std::uint32_t mask;
    NavigationCommand command;
};

constexpr std::array<RepeatedCommand, 8> REPEATED_COMMANDS = {{
    {0, 0x40, NavigationCommand::cancel},
    {1, 0x80, NavigationCommand::context},
    {2, 0x100, NavigationCommand::next},
    {3, 0x200, NavigationCommand::previous},
    {6, 0x1000, NavigationCommand::up},
    {7, 0x2000, NavigationCommand::down},
    {4, 0x400, NavigationCommand::left},
    {5, 0x800, NavigationCommand::right},
}};
}

namespace {

bool press_repeated(ButtonRepeat& repeat, std::uint32_t current, std::uint32_t previous, std::uint32_t mask, NavigationEvent* navigation,
                    NavigationCommand command, std::uint32_t time, bool pointer_mode) {
    auto* const state = engine::gui::GuiState::instance();
    if (state == nullptr || (mask & current) == 0) {
        return false;
    }
    if ((mask & (previous & 0xffff)) != 0) {
        if (pointer_mode) {
            return false;
        }
        if (repeat.phase == engine::gui::ButtonRepeatPhase::repeating) {
            if (time - repeat.time < REPEAT_INTERVAL_MILLISECONDS) {
                return false;
            }
            repeat.time = time;
        } else if (repeat.phase == engine::gui::ButtonRepeatPhase::initial_delay) {
            if (time - repeat.time < 0x12cu) {
                return false;
            }
            repeat.time = time;
            repeat.phase = engine::gui::ButtonRepeatPhase::repeating;
        } else {
            return false;
        }
        navigation->pressed = engine::gui::NavigationPressState::repeated;
        navigation->direction_x = 0.0f;
        navigation->direction_y = 0.0f;
        navigation->angle = 0.0f;
        navigation->magnitude = 0.0f;
        navigation->command = command;
        return state->send_navigation_event( navigation);
    }
    if (!pointer_mode) {
        navigation->pressed = engine::gui::NavigationPressState::pressed;
        repeat.phase = engine::gui::ButtonRepeatPhase::initial_delay;
        repeat.time = time;
        navigation->direction_x = 0.0f;
        navigation->direction_y = 0.0f;
        navigation->angle = 0.0f;
        navigation->magnitude = 0.0f;
        navigation->command = command;
        return state->send_navigation_event( navigation);
    }
    auto const layout = state->layout;
    if (repeat.release_pending && time - repeat.time <= DOUBLE_CLICK_MILLISECONDS) {
        auto const handled = state->send_pointer_button_event( engine::MouseButton::left, engine::gui::ButtonAction::double_clicked, &layout);
        repeat.release_pending = false;
        return handled;
    }
    auto const handled = state->send_pointer_button_event( engine::MouseButton::left, engine::gui::ButtonAction::pressed, &layout);
    repeat.time = time;
    repeat.release_pending = true;
    return handled;
}

bool release_repeated(ButtonRepeat& repeat, std::uint32_t current, std::uint32_t previous, std::uint32_t mask, NavigationEvent* navigation,
                      NavigationCommand command, bool pointer_mode) {
    auto* const state = engine::gui::GuiState::instance();
    if (state == nullptr || (mask & previous) == 0 || (mask & current) != 0) {
        return false;
    }
    if (pointer_mode) {
        auto const layout = state->layout;
        return state->send_pointer_button_event( engine::MouseButton::left, engine::gui::ButtonAction::released, &layout);
    }
    navigation->pressed = engine::gui::NavigationPressState::released;
    navigation->direction_x = 0.0f;
    navigation->direction_y = 0.0f;
    navigation->angle = 0.0f;
    navigation->magnitude = 0.0f;
    navigation->command = command;
    repeat.phase = engine::gui::ButtonRepeatPhase::idle;
    return state->send_navigation_event( navigation);
}

bool press_primary(HeadMountedGuiState* head_mounted, GuiState* state, std::uint32_t time) {
    if (head_mounted->primary_pressed) {
        return false;
    }
    head_mounted->primary_pressed = true;
    auto const layout = head_mounted->pending_layout;
    auto button_state = engine::gui::ButtonAction::pressed;
    if (head_mounted->controller_first_flag && time - static_cast<std::uint32_t>(head_mounted->controller_first_value) <= DOUBLE_CLICK_MILLISECONDS) {
        head_mounted->controller_first_flag = false;
        button_state = engine::gui::ButtonAction::double_clicked;
    } else {
        head_mounted->controller_first_flag = true;
        head_mounted->controller_first_value = static_cast<std::int32_t>(time);
    }
    return state->send_pointer_button_event( engine::MouseButton::left, button_state, &layout);
}

bool press_secondary(HeadMountedGuiState* head_mounted, GuiState* state, std::uint32_t time) {
    if (head_mounted->secondary_pressed) {
        return false;
    }
    head_mounted->secondary_pressed = true;
    auto const layout = head_mounted->pending_layout;
    auto button_state = engine::gui::ButtonAction::pressed;
    if (head_mounted->controller_second_flag && time - static_cast<std::uint32_t>(head_mounted->controller_second_value) <= DOUBLE_CLICK_MILLISECONDS) {
        head_mounted->controller_second_flag = false;
        button_state = engine::gui::ButtonAction::double_clicked;
    } else {
        head_mounted->controller_second_flag = true;
        head_mounted->controller_second_value = static_cast<std::int32_t>(time);
    }
    return state->send_pointer_button_event( engine::MouseButton::right, button_state, &layout);
}

bool release_secondary(HeadMountedGuiState* head_mounted) {
    if (!head_mounted->secondary_pressed) {
        return false;
    }
    head_mounted->secondary_pressed = false;
    auto const layout = head_mounted->pending_layout;
    return engine::gui::GuiState::instance()->send_pointer_button_event( engine::MouseButton::right, engine::gui::ButtonAction::released, &layout);
}

bool scroll_head_mounted(HeadMountedGuiState* head_mounted, GuiState* state, float horizontal, float vertical, float seconds) {
    auto const scale = seconds * STICK_SCROLL_RATE;
    auto const accumulated_x = head_mounted->scroll_accumulator.x - horizontal * scale;
    head_mounted->scroll_accumulator.x = accumulated_x;
    auto const accumulated_y = vertical * scale + head_mounted->scroll_accumulator.y;
    auto const x = static_cast<std::int32_t>(accumulated_x);
    auto const y = static_cast<std::int32_t>(accumulated_y);
    head_mounted->scroll_accumulator.y = accumulated_y;
    Point delta = {.x = x, .y = y};
    auto step_x = x;
    auto step_y = y;
    if (static_cast<std::uint32_t>(wrapped_absolute(x)) <= SCROLL_DEAD_ZONE) {
        step_x = 0;
        delta.x = 0;
    }
    if (static_cast<std::uint32_t>(wrapped_absolute(y)) <= SCROLL_DEAD_ZONE) {
        step_y = 0;
        delta.y = 0;
    }
    if ((step_x | step_y) == 0) {
        return false;
    }
    head_mounted->scroll_accumulator.x = accumulated_x - static_cast<float>(step_x);
    head_mounted->scroll_accumulator.y = accumulated_y - static_cast<float>(step_y);
    auto const layout = head_mounted->pending_layout;
    engine::gui::WheelMotion const motion = {.delta = {.x = static_cast<float>(delta.x), .y = static_cast<float>(delta.y)}};
    return state->send_scroll_event(&motion, &layout);
}

void release_head_mounted_buttons(HeadMountedGuiState* head_mounted, GuiState* state) {
    if (head_mounted->primary_pressed) {
        head_mounted->primary_pressed = false;
        state->send_pointer_button_event( engine::MouseButton::left, engine::gui::ButtonAction::released, &state->layout);
    }
    if (head_mounted->secondary_pressed) {
        head_mounted->secondary_pressed = false;
        state->send_pointer_button_event( engine::MouseButton::right, engine::gui::ButtonAction::released, &state->layout);
    }
}

bool navigate_tracked_mouse(HeadMountedGuiState* head_mounted, GuiState* state, std::uint32_t time, float seconds) {
    auto const& down = mouse_state().buttons_down;
    auto current = with_flag(engine::MouseButtonMask{}, engine::MouseButtonMask::left, down[0] != 0);
    current = with_flag(current, engine::MouseButtonMask::right, down[1] != 0);
    current = with_flag(current, engine::MouseButtonMask::middle, down[2] != 0);
    auto& masks = mouse_button_masks();
    auto const previous = masks.current;
    auto const changed = current ^ previous;
    masks.pressed = changed & current;
    masks.released = changed & previous;
    masks.previous = previous;
    masks.current = current;
    if (head_mounted->active != engine::gui::HeadMountedPointerMode::controller || !head_mounted->pending_layout_valid) {
        release_head_mounted_buttons(head_mounted, state);
        return false;
    }
    bool handled = false;
    if (masks.pressed != engine::MouseButtonMask{}) {
        if (has_flag(masks.pressed, engine::MouseButtonMask::left | engine::MouseButtonMask::middle)) {
            handled = press_primary(head_mounted, state, time);
        }
        if (has_flag(masks.pressed, engine::MouseButtonMask::right)) {
            auto const pressed = press_secondary(head_mounted, engine::gui::GuiState::instance(), time);
            handled = pressed || handled;
        }
    }
    if (masks.released != engine::MouseButtonMask{}) {
        if (has_flag(masks.released, engine::MouseButtonMask::left | engine::MouseButtonMask::middle)) {
            auto released = false;
            if (head_mounted->primary_pressed) {
                auto* const current_state = engine::gui::GuiState::instance();
                head_mounted->primary_pressed = false;
                auto const layout = head_mounted->pending_layout;
                released = current_state->send_pointer_button_event( engine::MouseButton::left, engine::gui::ButtonAction::released, &layout);
            }
            handled = released || handled;
        }
        if (has_flag(masks.released, engine::MouseButtonMask::right)) {
            auto const released = release_secondary(head_mounted);
            handled = released || handled;
        }
    }
    auto const stick = tracked_stick_input();
    auto const horizontal_square = stick.x * stick.x;
    auto const vertical_square = stick.y * stick.y;
    auto const length_squared = horizontal_square + vertical_square;
    if (!(length_squared > 0.010000001f)) {
        return handled;
    }
    auto const signed_vertical = stick.y < 0.0f ? -vertical_square : vertical_square;
    auto const signed_horizontal = stick.x < 0.0f ? horizontal_square : -horizontal_square;
    auto* const current_state = engine::gui::GuiState::instance();
    auto const scale = seconds * STICK_SCROLL_RATE;
    auto const accumulated_x = signed_horizontal * scale + head_mounted->scroll_accumulator.x;
    auto const accumulated_y = signed_vertical * scale + head_mounted->scroll_accumulator.y;
    auto const x = static_cast<std::int32_t>(accumulated_x);
    auto const y = static_cast<std::int32_t>(accumulated_y);
    head_mounted->scroll_accumulator.x = accumulated_x;
    head_mounted->scroll_accumulator.y = accumulated_y;
    Point delta = {.x = x, .y = y};
    auto step_x = x;
    auto step_y = y;
    if (static_cast<std::uint32_t>(wrapped_absolute(x)) <= SCROLL_DEAD_ZONE) {
        step_x = 0;
        delta.x = 0;
    }
    if (static_cast<std::uint32_t>(wrapped_absolute(y)) <= SCROLL_DEAD_ZONE) {
        step_y = 0;
        delta.y = 0;
    }
    auto scrolled = false;
    if ((step_x | step_y) != 0) {
        head_mounted->scroll_accumulator.x = accumulated_x - static_cast<float>(step_x);
        head_mounted->scroll_accumulator.y = accumulated_y - static_cast<float>(step_y);
        auto const layout = head_mounted->pending_layout;
        engine::gui::WheelMotion const motion = {.delta = {.x = static_cast<float>(delta.x), .y = static_cast<float>(delta.y)}};
        scrolled = current_state->send_scroll_event(&motion, &layout);
    }
    return scrolled || handled;
}

bool navigate_head_mounted_controller(ControllerActionState* actions, HeadMountedGuiState* head_mounted, GuiState* state, std::uint32_t time,
                                      float seconds) {
    if (!head_mounted_gui_input_active) {
        head_mounted->primary_pressed = false;
        head_mounted->secondary_pressed = false;
        return false;
    }
    if (head_mounted->active != engine::gui::HeadMountedPointerMode::controller || !head_mounted->pending_layout_valid) {
        release_head_mounted_buttons(head_mounted, state);
        return false;
    }
    bool handled = false;
    std::uint32_t current = actions->action_bits;
    std::uint32_t previous = actions->previous_action_bits;
    if (current != 0 && current != previous) {
        if ((current & primary_bit) != 0 && (previous & primary_bit) == 0) {
            handled = press_primary(head_mounted, state, time);
        }
        current = actions->action_bits;
        if ((current & secondary_bit) != 0 && (actions->previous_action_bits & secondary_bit) == 0) {
            auto const pressed = press_secondary(head_mounted, engine::gui::GuiState::instance(), time);
            handled = pressed || handled;
        }
        current = actions->action_bits;
    }
    previous = actions->previous_action_bits;
    if (previous != 0 && current != previous) {
        if ((previous & primary_bit) != 0 && (current & primary_bit) == 0) {
            auto released = false;
            if (head_mounted->primary_pressed) {
                auto* const current_state = engine::gui::GuiState::instance();
                head_mounted->primary_pressed = false;
                auto const layout = head_mounted->pending_layout;
                released = current_state->send_pointer_button_event( engine::MouseButton::left, engine::gui::ButtonAction::released, &layout);
                previous = actions->previous_action_bits;
            }
            handled = released || handled;
        }
        if ((previous & secondary_bit) != 0 && (actions->action_bits & secondary_bit) == 0) {
            auto const released = release_secondary(head_mounted);
            handled = released || handled;
        }
    }
    current = actions->action_bits;
    if ((current & 0xau) == 0) {
        return handled;
    }
    auto const signed_square = [](float value) { return value < 0.0f ? -(value * value) : value * value; };
    auto const horizontal = signed_square(actions->axes[0]) + signed_square(actions->axes[4]);
    auto const vertical = signed_square(actions->axes[1]) + signed_square(actions->axes[5]);
    auto const scrolled = scroll_head_mounted(head_mounted, engine::gui::GuiState::instance(), horizontal, vertical, seconds);
    return scrolled || handled;
}

bool navigate_with_pointer(ControllerActionState* actions, std::uint32_t time, float seconds, float sensitivity) {
    NavigationEvent navigation{};
    auto const action_bits = static_cast<std::uint8_t>(actions->action_bits);
    navigation.stick_active = ((action_bits >> 5) & 1) != 0;
    navigation.second_active = ((action_bits >> 6) & 1) != 0;
    bool handled = false;
    std::uint32_t current = actions->action_bits;
    std::uint32_t previous = actions->previous_action_bits;
    auto& repeats = button_repeats();
    if (current != 0 && current != previous) {
        auto clicked = false;
        auto* const state = engine::gui::GuiState::instance();
        if (state != nullptr && (current & primary_bit) != 0 && (previous & primary_bit) == 0) {
            auto const layout = state->layout;
            if (double_click_pending == 1 && time - double_click_time <= DOUBLE_CLICK_MILLISECONDS) {
                clicked = state->send_pointer_button_event( engine::MouseButton::left, engine::gui::ButtonAction::double_clicked, &layout);
                double_click_pending = 0;
            } else {
                clicked = state->send_pointer_button_event( engine::MouseButton::left, engine::gui::ButtonAction::pressed, &layout);
                double_click_time = time;
                double_click_pending = 1;
            }
        }
        handled = clicked;
        for (auto const& entry : REPEATED_COMMANDS) {
            auto const pressed = press_repeated(repeats[entry.repeat_index], actions->action_bits, actions->previous_action_bits, entry.mask,
                                                &navigation, entry.command, time, false);
            handled = pressed || handled;
        }
        current = actions->action_bits;
    }
    previous = actions->previous_action_bits;
    if (previous != 0 && current != previous) {
        auto clicked = false;
        auto* const state = engine::gui::GuiState::instance();
        if (state != nullptr && (previous & primary_bit) != 0 && (current & primary_bit) == 0) {
            auto const layout = state->layout;
            clicked = state->send_pointer_button_event( engine::MouseButton::left, engine::gui::ButtonAction::released, &layout);
        }
        for (auto const& entry : REPEATED_COMMANDS) {
            auto const released = release_repeated(repeats[entry.repeat_index], actions->action_bits, actions->previous_action_bits, entry.mask,
                                                   &navigation, entry.command, false);
            handled = released || handled;
        }
        handled = clicked || handled;
        current = actions->action_bits;
    }
    auto stick_sent = false;
    if ((current & left_stick_bit) != 0) {
        navigation.command = NavigationCommand::stick;
        navigation.pressed = engine::gui::NavigationPressState::released;
        navigation.direction_x = actions->axes[0];
        navigation.direction_y = actions->axes[1];
        navigation.angle = actions->axes[3];
        navigation.magnitude = actions->axes[2];
        auto const sent = engine::gui::GuiState::instance()->send_navigation_event( &navigation);
        if (sent || handled) {
            handled = true;
        } else if (!(navigation.magnitude > 0.1f)) {
            stick_repeat_state = StickRepeatState::idle;
            navigation.command = NavigationCommand::stick_step;
            navigation.pressed = engine::gui::NavigationPressState::released;
            handled =engine::gui::GuiState::instance()->send_navigation_event( &navigation);
        } else {
            auto const phase = stick_repeat_state;
            auto next_phase = StickRepeatState::waiting_for_delay;
            auto wait = false;
            if (phase == StickRepeatState::waiting_for_delay) {
                wait = time - stick_repeat_time <= 0x12bu;
                next_phase = StickRepeatState::repeating;
                if (!wait) {
                    stick_repeat_state = next_phase;
                }
            } else if (phase == StickRepeatState::repeating) {
                wait = time - stick_repeat_time <= REPEAT_INTERVAL_MILLISECONDS;
                next_phase = StickRepeatState::repeating;
            } else {
                stick_repeat_state = next_phase;
            }
            if (wait) {
                handled = false;
            } else {
                stick_repeat_time = time;
                navigation.pressed = next_phase == StickRepeatState::repeating ? engine::gui::NavigationPressState::repeated : engine::gui::NavigationPressState::pressed;
                navigation.command = NavigationCommand::stick_step;
                handled = engine::gui::GuiState::instance()->send_navigation_event( &navigation);
            }
            stick_sent = true;
        }
    }
    if (!stick_sent && stick_repeat_state != StickRepeatState::idle) {
        navigation.direction_x = 0.0f;
        navigation.direction_y = 0.0f;
        navigation.angle = 0.0f;
        navigation.magnitude = 0.0f;
        stick_repeat_state = StickRepeatState::idle;
        navigation.command = NavigationCommand::stick_step;
        navigation.pressed = engine::gui::NavigationPressState::released;
        auto const stopped = engine::gui::GuiState::instance()->send_navigation_event( &navigation);
        handled = stopped || handled;
    }
    if ((actions->action_bits & right_stick_bit) == 0) {
        pointer_speed = 0.0f;
        return handled;
    }
    auto const rate = scale_factor() * sensitivity;
    auto const upper_speed = rate * POINTER_SPEED_RATE;
    auto const raw_speed = actions->axes[6] * (upper_speed * seconds) + pointer_speed;
    auto const lower_speed = -(rate * POINTER_SPEED_RATE);
    auto const limited_speed = raw_speed < upper_speed ? raw_speed : upper_speed;
    auto const speed = raw_speed > lower_speed ? limited_speed : lower_speed;
    pointer_speed = speed;
    auto const& viewport = viewport_storage();
    auto& accumulated = accumulated_pointer();
    auto const horizontal_target = static_cast<std::int32_t>(actions->axes[4] * speed * seconds + accumulated.x);
    auto const horizontal_end = viewport.width + viewport.x;
    auto const horizontal_limited = horizontal_target < horizontal_end ? horizontal_target : horizontal_end;
    auto const horizontal_clamped = viewport.x < horizontal_target ? horizontal_limited : viewport.x;
    auto const vertical_target = static_cast<std::int32_t>(speed * -actions->axes[5] * seconds + accumulated.y);
    auto const vertical_end = viewport.height + viewport.y;
    auto const vertical_limited = vertical_target < vertical_end ? vertical_target : vertical_end;
    auto const vertical_clamped = viewport.y < vertical_target ? vertical_limited : viewport.y;
    auto const x = static_cast<float>(horizontal_clamped);
    auto const y = static_cast<float>(vertical_clamped);
    auto const cursor_x = static_cast<std::int32_t>(x);
    auto const cursor_y = static_cast<std::int32_t>(y);
    accumulated = {.x = x, .y = y};
    auto* const renderer = engine::Renderer::instance();
    engine::CursorCapture current_cursor;
    renderer->get_cursor_capture(&current_cursor);
    if (current_cursor.position.x == cursor_x && current_cursor.position.y == cursor_y) {
        return handled;
    }
    renderer->set_cursor_position({.x = cursor_x, .y = cursor_y});
    auto* const state = engine::gui::GuiState::instance();
    if (state == nullptr) {
        return handled;
    }
    engine::gui::GuiLayout layout{};
    if (!state->pointer_hit_for_screen( cursor_x, cursor_y, &layout)) {
        return handled;
    }
    if (engine::gui::GuiState::instance()->head_mounted != nullptr) {
        return handled;
    }
    engine::gui::GuiState::instance()->apply_layout(&layout);
    return handled;
}

}

}

namespace nolimits {

bool gui_controller_navigation(engine::ControllerActionState* actions, std::uint32_t time, float seconds, float sensitivity) {
    auto* const state = engine::gui::GuiState::instance();
    if (state == nullptr) {
        return false;
    }
    auto* const head_mounted = state->head_mounted.get();
    if (head_mounted == nullptr) {
        return engine::gui::navigate_with_pointer(actions, time, seconds, sensitivity);
    }
    if (engine::gui::mouse_state().tracking != 0) {
        return engine::gui::navigate_tracked_mouse(head_mounted, state, time, seconds);
    }
    return engine::gui::navigate_head_mounted_controller(actions, head_mounted, state, time, seconds);
}

}
