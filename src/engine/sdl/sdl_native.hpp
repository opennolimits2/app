#pragma once

#include "engine/abstract_input.hpp"
#include "engine/back_buffer_size.hpp"
#include "engine/controller_state.hpp"
#include "engine/controller_stick.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/key_code.hpp"
#include "engine/sdl/native_window.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>

namespace engine::sdl {

struct ProcessorCounts {
    std::uint32_t physical = 1;
    std::uint32_t packages = 1;
};

struct SystemVersionNumbers {
    std::uint16_t major = 0;
    std::uint16_t minor = 0;
    std::uint16_t patch = 0;
};

struct SystemNames {
    std::string machine;
    std::string system;
    std::string release;
    std::string version;
};

enum class ApplicationEventSubtype : std::int32_t {
    timer = 1,
    wake_up = 2,
    close_request = 3,
    message = 4,
};

struct SDLControllerInput : AbstractInput {
    std::int32_t poll_active_controller() override;
    bool poll_state(std::int32_t index, ControllerState* destination) override;
    void set_polling_enabled(bool enabled) override;
    void notify_button_masks(std::uint16_t high, std::uint16_t low) override;
    static void process_event(SDL_Event const& event);

private:
    static float normalized_axis(Sint16 value);
    static ControllerStick stick_from_axes(float x, float y, float dead_zone);
    static float trigger_value(SDL_Gamepad* handle, SDL_GamepadAxis axis);
};

struct SDLKeyTranslation {
    KeyCode key = KeyCode::none;
    std::uint8_t scan_code = 0;

    static SDLKeyTranslation translate(SDL_Scancode scancode, SDL_Keycode character);
};

inline SDL_Window* native_window(NativeWindow const& window) {
    return static_cast<SDL_Window*>(window.window);
}

std::uint32_t application_event_type();
void post_application_event(ApplicationEventSubtype subtype, void* first_data, std::uint32_t second_data);
std::string const& comma_numeric_locale_name();
float window_pixel_scale(NativeWindow const& window);
float desktop_pixel_scale(int display = 0);
float window_display_scale(NativeWindow const& window);
float desktop_display_scale(int display = 0);
int active_display_index();
int display_containing_rectangle(gui::Rect const& rectangle);
ProcessorCounts probe_processor_counts();
SystemVersionNumbers probe_system_version();
std::optional<SystemNames> probe_system_names();
BackBufferSize drawable_size(NativeWindow const& window);

}
