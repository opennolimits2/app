#include "engine/sdl/sdl_native.hpp"

#include "engine/controller_state.hpp"
#include "engine/controller_stick.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace engine::sdl {
namespace {
constexpr float AXIS_RANGE = 32767.0f;

constexpr float TRIGGER_THRESHOLD = 30.0f / 255.0f;

constexpr std::size_t flag_mask_index = 0;

constexpr std::size_t button_mask_index = 2;

struct ButtonBit {
    SDL_GamepadButton button;
    std::uint16_t mask;
};

constexpr std::array BUTTON_BITS = {
    ButtonBit{SDL_GAMEPAD_BUTTON_WEST, 1u << 0},
    ButtonBit{SDL_GAMEPAD_BUTTON_NORTH, 1u << 1},
    ButtonBit{SDL_GAMEPAD_BUTTON_SOUTH, 1u << 2},
    ButtonBit{SDL_GAMEPAD_BUTTON_EAST, 1u << 3},
    ButtonBit{SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 1u << 4},
    ButtonBit{SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 1u << 5},
    ButtonBit{SDL_GAMEPAD_BUTTON_DPAD_LEFT, 1u << 6},
    ButtonBit{SDL_GAMEPAD_BUTTON_DPAD_RIGHT, 1u << 7},
    ButtonBit{SDL_GAMEPAD_BUTTON_DPAD_UP, 1u << 8},
    ButtonBit{SDL_GAMEPAD_BUTTON_DPAD_DOWN, 1u << 9},
    ButtonBit{SDL_GAMEPAD_BUTTON_START, 1u << 10},
    ButtonBit{SDL_GAMEPAD_BUTTON_BACK, 1u << 11},
    ButtonBit{SDL_GAMEPAD_BUTTON_LEFT_STICK, 1u << 12},
    ButtonBit{SDL_GAMEPAD_BUTTON_RIGHT_STICK, 1u << 13},
};

struct OpenController {
    SDL_JoystickID instance = 0;
    SDL_Gamepad* handle = nullptr;
    ControllerStick previous_left;
    ControllerStick previous_right;
};

struct ControllerRegistry {
    std::mutex mutex;
    std::vector<OpenController> controllers;
    std::atomic<bool> vibration_enabled = true;
};

ControllerRegistry& registry() {
    static ControllerRegistry instance;
    return instance;
}

void rumble_all(std::uint16_t first_motor, std::uint16_t second_motor) {
    auto& state = registry();
    std::lock_guard const guard(state.mutex);
    for (auto const& controller : state.controllers) {
        SDL_RumbleGamepad(controller.handle, first_motor, second_motor, INT32_MAX);
    }
}
}

std::int32_t SDLControllerInput::poll_active_controller() {
    auto& state = registry();
    std::lock_guard const guard(state.mutex);
    auto const found = std::find_if(state.controllers.begin(), state.controllers.end(),
                                    [](OpenController const& controller) { return SDL_GamepadConnected(controller.handle) == true; });
    return found == state.controllers.end() ? -1 : static_cast<std::int32_t>(found->instance);
}

bool SDLControllerInput::poll_state(std::int32_t index, ControllerState* destination) {
    *destination = {};
    auto& state = registry();
    std::lock_guard const guard(state.mutex);
    auto const found = std::find_if(state.controllers.begin(), state.controllers.end(),
                                    [&](OpenController const& controller) { return controller.instance == static_cast<SDL_JoystickID>(index); });
    if (found == state.controllers.end() || SDL_GamepadConnected(found->handle) != true) {
        return false;
    }
    auto* const handle = found->handle;
    auto const left = stick_from_axes(normalized_axis(SDL_GetGamepadAxis(handle, SDL_GAMEPAD_AXIS_LEFTX)),
                                      -normalized_axis(SDL_GetGamepadAxis(handle, SDL_GAMEPAD_AXIS_LEFTY)), 7849.0f / AXIS_RANGE);
    auto const right = stick_from_axes(normalized_axis(SDL_GetGamepadAxis(handle, SDL_GAMEPAD_AXIS_RIGHTX)),
                                       -normalized_axis(SDL_GetGamepadAxis(handle, SDL_GAMEPAD_AXIS_RIGHTY)), 8689.0f / AXIS_RANGE);
    std::uint16_t flags = 1u << 0;
    if (left.is_active()) {
        flags |= 1u << 1;
    }
    if (left.differs(found->previous_left)) {
        flags |= 1u << 2;
    }
    if (right.is_active()) {
        flags |= 1u << 3;
    }
    if (right.differs(found->previous_right)) {
        flags |= 1u << 4;
    }
    found->previous_left = left;
    found->previous_right = right;
    std::uint16_t buttons = 0;
    for (auto const& bit : BUTTON_BITS) {
        if (SDL_GetGamepadButton(handle, bit.button)) {
            buttons |= bit.mask;
        }
    }
    destination->axes = {.left_stick = left,
                         .right_stick = right,
                         .left_trigger = trigger_value(handle, SDL_GAMEPAD_AXIS_LEFT_TRIGGER),
                         .right_trigger = trigger_value(handle, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)};
    destination->button_masks[flag_mask_index] = flags;
    destination->button_masks[button_mask_index] = buttons;
    return true;
}

void SDLControllerInput::set_polling_enabled(bool enabled) {
    registry().vibration_enabled.store(enabled, std::memory_order_release);
    if (!enabled) {
        rumble_all(0, 0);
    }
}

void SDLControllerInput::notify_button_masks(std::uint16_t first_motor, std::uint16_t second_motor) {
    if (!registry().vibration_enabled.load(std::memory_order_acquire)) {
        return;
    }
    rumble_all(first_motor, second_motor);
}

float SDLControllerInput::normalized_axis(Sint16 value) {
    return std::max(static_cast<float>(value) / AXIS_RANGE, -1.0f);
}

ControllerStick SDLControllerInput::stick_from_axes(float x, float y, float dead_zone) {
    ControllerStick stick;
    auto const magnitude = std::sqrt(x * x + y * y);
    if (magnitude >= dead_zone && magnitude > 0.0f) {
        auto const rescaled = std::min((magnitude - dead_zone) / (1.0f - dead_zone), 1.0f) / magnitude;
        stick.x = x * rescaled;
        stick.y = y * rescaled;
    }
    stick.update_polar();
    return stick;
}

float SDLControllerInput::trigger_value(SDL_Gamepad* handle, SDL_GamepadAxis axis) {
    auto const value = std::max(static_cast<float>(SDL_GetGamepadAxis(handle, axis)) / AXIS_RANGE, 0.0f);
    if (value < TRIGGER_THRESHOLD) {
        return 0.0f;
    }
    return std::min((value - TRIGGER_THRESHOLD) / (1.0f - TRIGGER_THRESHOLD), 1.0f);
}

void SDLControllerInput::process_event(SDL_Event const& event) {
    auto const instance = event.gdevice.which;
    if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
        if (!SDL_IsGamepad(instance)) {
            return;
        }
        auto& state = registry();
        std::lock_guard const guard(state.mutex);
        auto const known = std::any_of(state.controllers.begin(), state.controllers.end(),
                                       [&](OpenController const& controller) { return controller.instance == instance; });
        if (known) {
            return;
        }
        auto* const handle = SDL_OpenGamepad(instance);
        if (handle == nullptr) {
            return;
        }
        state.controllers.push_back({.instance = instance, .handle = handle});
        return;
    }
    if (event.type != SDL_EVENT_GAMEPAD_REMOVED) {
        return;
    }
    auto& state = registry();
    std::lock_guard const guard(state.mutex);
    auto const found = std::find_if(state.controllers.begin(), state.controllers.end(),
                                    [&](OpenController const& controller) { return controller.instance == instance; });
    if (found == state.controllers.end()) {
        return;
    }
    SDL_CloseGamepad(found->handle);
    state.controllers.erase(found);
}
}
