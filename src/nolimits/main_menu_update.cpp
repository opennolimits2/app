#include "nolimits/main_menu_pointer_state.hpp"

#include "engine/renderer.hpp"
#include "engine/sound_layer.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/vector.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_menu_holder.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/scene_object_instance.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
namespace {
struct FrameButton {
    engine::VirtualRealityFrameFlag flag = {};
    std::uint32_t button = 0;
};

constexpr std::array<FrameButton, 7> FRAME_BUTTONS = {{
    {.flag = engine::VirtualRealityFrameFlag::recenter, .button = 0x40},
    {.flag = engine::VirtualRealityFrameFlag::open_menu, .button = 0x80},
    {.flag = engine::VirtualRealityFrameFlag::next_seat, .button = 0x100},
    {.flag = engine::VirtualRealityFrameFlag::next_car, .button = 0x200},
    {.flag = engine::VirtualRealityFrameFlag::next_train, .button = 0x400},
    {.flag = engine::VirtualRealityFrameFlag::enter_exit_ride, .button = 0x800},
    {.flag = engine::VirtualRealityFrameFlag::change_view_mode, .button = 0x1000},
}};

constexpr float TRIGGER_THRESHOLD = 0.5f;
constexpr float STICK_THRESHOLD_SQUARED = 0.1f * 0.1f;
constexpr float MILLISECONDS_TO_SECONDS = 0.001f;
constexpr float CONTROLLER_PULSE_FREQUENCY = 10.0f;

std::uint32_t pending_event_buttons(std::uint32_t event) {
    switch (event) {
        case 1:
            return 0x40;
        case 2:
            return 0x80;
        case 3:
            return 0x800;
        case 4:
            return 0x100;
        case 5:
            return 0x200;
        case 6:
            return 0x400;
        case 7:
            return 0x2000;
        case 8:
            return 0x4000;
        default:
            return 0;
    }
}

std::uint32_t elapsed_since_release(bool released, std::uint32_t time, std::uint32_t release_time) {
    return released ? time - release_time : UINT32_MAX;
}
}

void MainMenuGestures::update(std::uint32_t time, MainMenuLayer const* first_layer, MainMenuLayer const* second_layer) {
    if (first_layer->input_active) {
        if (first_layer->first_button || first_layer->trigger > TRIGGER_THRESHOLD) {
            first_state = GestureState::held;
        } else if (first_state == GestureState::held) {
            first_release_time = time;
            first_released = true;
            first_state = GestureState::released;
        }
    } else {
        first_released = false;
        first_state = GestureState::inactive;
    }
    if (second_layer->input_active) {
        if (second_layer->first_button || second_layer->trigger > TRIGGER_THRESHOLD) {
            second_state = GestureState::held;
        } else if (second_state == GestureState::held) {
            second_release_time = time;
            second_released = true;
            second_state = GestureState::released;
        }
    } else {
        second_released = false;
        second_state = GestureState::inactive;
    }
    if (active_hand == ActiveHand::none) {
        if (first_layer->input_active || second_layer->input_active) {
            active_hand = second_layer->input_active ? ActiveHand::second : ActiveHand::first;
        }
        return;
    }
    if (active_hand == ActiveHand::second) {
        if (!second_layer->input_active) {
            active_hand = ActiveHand::none;
            return;
        }
    } else if (active_hand == ActiveHand::first) {
        if (!first_layer->input_active) {
            active_hand = ActiveHand::none;
            return;
        }
    } else {
        return;
    }
    if (!first_released && !second_released) {
        return;
    }
    auto const first_elapsed = elapsed_since_release(first_released, time, first_release_time);
    auto const second_elapsed = elapsed_since_release(second_released, time, second_release_time);
    if (first_elapsed < second_elapsed) {
        active_hand = ActiveHand::first;
        return;
    }
    if (second_elapsed < first_elapsed) {
        active_hand = ActiveHand::second;
    }
}

void MainMenuContent::update(std::uint32_t time) {
    pointer_state.gestures.update(time, &first_layer, &second_layer);
    auto const first_rumble = first_layer.rumble_strength > 0.0f && first_layer.rumble_milliseconds != 0;
    auto const second_rumble = second_layer.rumble_strength > 0.0f && second_layer.rumble_milliseconds != 0;
    auto* const display = engine::head_mounted_display();
    if (first_rumble || second_rumble) {
        auto const first_seconds = static_cast<float>(first_layer.rumble_milliseconds) * MILLISECONDS_TO_SECONDS;
        auto const second_seconds = static_cast<float>(second_layer.rumble_milliseconds) * MILLISECONDS_TO_SECONDS;
        display->vibrate(CONTROLLER_PULSE_FREQUENCY, first_layer.rumble_strength, first_seconds, CONTROLLER_PULSE_FREQUENCY, second_layer.rumble_strength,
                         second_seconds);
        if (first_rumble) {
            first_layer.rumble_milliseconds = 0;
            first_layer.rumble_strength = 0.0f;
        }
        if (second_rumble) {
            second_layer.rumble_milliseconds = 0;
            second_layer.rumble_strength = 0.0f;
        }
    }
    head_mounted_user_present.store(display->user_present.load(std::memory_order_acquire), std::memory_order_release);
    std::uint32_t buttons = 0;
    std::uint32_t pointer_flags = 0;
    std::uint32_t event = 0;
    engine::Vector3<float> event_vector;
    if (first_layer.input_active) {
        buttons = static_cast<std::uint32_t>(first_layer.first_button) << 2;
        if (first_layer.second_button) {
            buttons |= 0x8;
        }
        if (first_layer.trigger > TRIGGER_THRESHOLD) {
            buttons |= 0x10;
        }
        controller_input.first_stick = first_layer.stick;
        auto const stick_squared = first_layer.stick.x * first_layer.stick.x + first_layer.stick.y * first_layer.stick.y;
        if (stick_squared > STICK_THRESHOLD_SQUARED) {
            pointer_flags = static_cast<std::uint32_t>(PointerFlag::first_pointer) | static_cast<std::uint32_t>(PointerFlag::first_stick);
        } else {
            controller_input.first_stick = {};
            pointer_flags = static_cast<std::uint32_t>(PointerFlag::first_pointer);
        }
        event = first_layer.pending_event;
        event_vector = first_layer.pending_event_vector;
        first_layer.pending_event = 0;
    } else {
        controller_input.first_stick = {};
    }
    if (second_layer.input_active) {
        if (second_layer.first_button) {
            buttons |= 0x1;
        }
        if (second_layer.second_button) {
            buttons |= 0x2;
        }
        if (second_layer.trigger > TRIGGER_THRESHOLD) {
            buttons |= 0x20;
        }
        controller_input.second_stick = second_layer.stick;
        auto const stick_squared = second_layer.stick.x * second_layer.stick.x + second_layer.stick.y * second_layer.stick.y;
        if (stick_squared > STICK_THRESHOLD_SQUARED) {
            pointer_flags |= static_cast<std::uint32_t>(PointerFlag::second_pointer) | static_cast<std::uint32_t>(PointerFlag::second_stick);
        } else {
            pointer_flags |= static_cast<std::uint32_t>(PointerFlag::second_pointer);
            controller_input.second_stick = {};
        }
        if (event == 0) {
            event = second_layer.pending_event;
            event_vector = second_layer.pending_event_vector;
            second_layer.pending_event = 0;
        }
    } else {
        controller_input.second_stick = {};
    }
    for (auto const& [flag, button] : FRAME_BUTTONS) {
        if (has_flag(pointer_state.gestures.extra_button_bits, flag)) {
            buttons |= button;
        }
    }
    if (event != 0) {
        buttons |= pending_event_buttons(event);
        if (fourth_object != nullptr) {
            auto* const layer = engine::SoundLayer::instance();
            engine::SoundLockScope scope;
            layer->stop(scope.lock, fourth_object.get());
            layer->set_position(scope.lock, fourth_object.get(), event_vector);
            layer->play(scope.lock, fourth_object.get(), false);
        }
    }
    controller_input.previous_pointer_flags = controller_input.pointer_flags;
    controller_input.pointer_flags = static_cast<std::uint16_t>(pointer_flags);
    auto const previous_buttons = controller_input.buttons;
    auto const changed = static_cast<std::uint32_t>(previous_buttons) ^ buttons;
    controller_input.flags = static_cast<std::uint16_t>(changed & buttons);
    controller_input.released = static_cast<std::uint16_t>(changed & previous_buttons);
    controller_input.previous_buttons = previous_buttons;
    controller_input.buttons = static_cast<std::uint16_t>(buttons);
    head_mounted_pointer_active = has_pointer_flag(pointer_flags, PointerFlag::first_pointer) || has_pointer_flag(pointer_flags, PointerFlag::second_pointer) ? 1 : 0;
}
}
