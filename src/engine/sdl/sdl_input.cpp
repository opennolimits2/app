#include "engine/sdl/sdl_input.hpp"

#include "engine/application_callback_handler.hpp"
#include "engine/console_front_end.hpp"
#include "engine/file_path.hpp"
#include "engine/renderer.hpp"
#include "engine/sdl/platform_timer.hpp"
#include "engine/sdl/sdl_application.hpp"
#include "engine/sdl/sdl_native.hpp"
#include "engine/sdl/sdl_native_console.hpp"
#include "engine/sdl/sdl_renderer.hpp"
#include "engine/sdl/sdl_renderer_state.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace engine::sdl {

namespace {

constexpr std::uint8_t DOUBLE_CLICK_COUNT = 2;
constexpr std::uint16_t LAST_TRANSLATED_KEY_CODE = 0x7e;
constexpr std::uint32_t FIRST_SURROGATE_OFFSET = 0x10000;
constexpr std::uint32_t surrogate_payload_bits = 10;
constexpr std::uint32_t surrogate_payload_mask = 0x3ff;

struct MousePoint {
    std::uint32_t window_id = 0;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t relative_x = 0;
    std::int32_t relative_y = 0;
};

void notify_clicks(std::uint8_t click_count, MouseButton button, gui::Point const* position) {
    renderer_listener()->on_mouse_click(button, gui::ButtonAction::pressed, position);
    if (click_count < DOUBLE_CLICK_COUNT) {
        return;
    }
    renderer_listener()->on_mouse_click(button, gui::ButtonAction::double_clicked, position);
}

ModifierMask modifier_flags(std::uint16_t modifiers) {
    auto flags = ModifierMask{};
    if ((modifiers & SDL_KMOD_SHIFT) != 0) {
        flags |= ModifierMask::shift;
    }
    if ((modifiers & SDL_KMOD_CTRL) != 0) {
        flags |= ModifierMask::control;
    }
    if ((modifiers & SDL_KMOD_ALT) != 0) {
        flags |= ModifierMask::option;
    }
    if ((modifiers & SDL_KMOD_GUI) != 0) {
        flags |= ModifierMask::command;
    }
    if ((modifiers & SDL_KMOD_CAPS) != 0) {
        flags |= ModifierMask::caps_lock;
    }
    return flags;
}

bool is_modifier_scancode(SDL_Scancode scancode) {
    switch (scancode) {
    case SDL_SCANCODE_LSHIFT:
    case SDL_SCANCODE_RSHIFT:
    case SDL_SCANCODE_LCTRL:
    case SDL_SCANCODE_RCTRL:
    case SDL_SCANCODE_LALT:
    case SDL_SCANCODE_RALT:
    case SDL_SCANCODE_LGUI:
    case SDL_SCANCODE_RGUI:
    case SDL_SCANCODE_CAPSLOCK:
        return true;
    default:
        return false;
    }
}

bool window_receives_key_events(NativeWindow const& window) {
    return application_active && window.open && !quit_requested();
}

void request_close() {
    auto& state = renderer_state();
    if (!state.window.open || quit_requested()) {
        return;
    }
    quit_requested() = state.message_depth != 0 || renderer_listener()->on_message(RendererMessage::close_request, nullptr);
}

void process_window_activation(bool gained) {
    if (auto* const platform = SDLRenderer::instance(); platform != nullptr) {
        platform->on_activation_changed(gained);
    }
    if (gained) {
        application_active = true;
        if (!renderer_ready || quit_requested()) {
            return;
        }
        update_modifier_keys({});
        auto activation = ApplicationActivation::activated;
        renderer_listener()->on_message(RendererMessage::activation, &activation);
        return;
    }
    if (application_active && renderer_ready && !quit_requested()) {
        auto activation = ApplicationActivation::deactivated;
        renderer_listener()->on_message(RendererMessage::activation, &activation);
        update_modifier_keys({});
    }
    application_active = false;
}

void process_window_minimized() {
    application_hidden = true;
    if (!window_receives_key_events(renderer_state().window)) {
        return;
    }
    update_modifier_keys({});
    auto activation = ApplicationActivation::miniaturized;
    renderer_listener()->on_message(RendererMessage::activation, &activation);
}

void process_window_resized() {
    auto& window = renderer_state().window;
    if (!window_receives_key_events(window)) {
        return;
    }
    auto const size = sdl::drawable_size(window);
    if (window.back_buffer_size.width == size.width && window.back_buffer_size.height == size.height) {
        return;
    }
    window.back_buffer_size = size;
    if (System::backing_scale_enabled() != 0) {
        System::stored_backing_scale_factor() = sdl::window_pixel_scale(window);
    }
    if (auto* const renderer = Renderer::instance(); renderer != nullptr) {
        BackBufferSize const resized = size;
        renderer->resize_back_buffer(&resized, 0);
    }
    if (auto* const platform = SDLRenderer::instance(); platform != nullptr) {
        platform->render_pending_frame();
    }
}

void process_display_changed() {
    auto* const platform = SDLRenderer::instance();
    if (platform == nullptr) {
        return;
    }
    platform->refresh_display();
    process_window_resized();
    renderer_listener()->on_message(RendererMessage::display_changed, nullptr);
}

void process_window_event(SDL_WindowEvent const& event) {
    switch (event.type) {
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        request_close();
        return;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        process_window_activation(true);
        return;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        process_window_activation(false);
        return;
    case SDL_EVENT_WINDOW_MINIMIZED:
    case SDL_EVENT_WINDOW_HIDDEN:
        process_window_minimized();
        return;
    case SDL_EVENT_WINDOW_RESTORED:
    case SDL_EVENT_WINDOW_SHOWN:
        application_hidden = false;
        return;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        process_window_resized();
        return;
    case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        process_display_changed();
        return;
    default:
        return;
    }
}

std::int32_t whole_motion(float motion, float& remainder) {
    remainder += motion;
    auto const whole = static_cast<std::int32_t>(remainder);
    remainder -= static_cast<float>(whole);
    return whole;
}

MousePoint mouse_point(SDL_Event const& event) {
    static float remainder_x = 0;
    static float remainder_y = 0;
    switch (event.type) {
    case SDL_EVENT_MOUSE_MOTION:
        return {.window_id = event.motion.windowID,
                .x = static_cast<std::int32_t>(event.motion.x),
                .y = static_cast<std::int32_t>(event.motion.y),
                .relative_x = whole_motion(event.motion.xrel, remainder_x),
                .relative_y = whole_motion(event.motion.yrel, remainder_y)};
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        return {.window_id = event.button.windowID, .x = static_cast<std::int32_t>(event.button.x), .y = static_cast<std::int32_t>(event.button.y)};
    case SDL_EVENT_MOUSE_WHEEL: {
        float x = 0;
        float y = 0;
        SDL_GetMouseState(&x, &y);
        return {.window_id = event.wheel.windowID, .x = static_cast<std::int32_t>(x), .y = static_cast<std::int32_t>(y)};
    }
    default:
        return {};
    }
}

void update_hidden_cursor(SDLRendererState& state, bool clamped) {
    if (state.cursor_hide_count < 1) {
        return;
    }
    if (clamped && !state.relative_mouse_mode) {
        if (!state.cursor_hidden) {
            return;
        }
        SDL_ShowCursor();
        state.cursor_hidden = false;
        return;
    }
    if (state.cursor_hidden) {
        return;
    }
    SDL_HideCursor();
    state.cursor_hidden = true;
}

void process_mouse_motion(SDL_Event const& event) {
    auto& state = renderer_state();
    state.filter_mouse_motion = true;
    if (!application_active) {
        return;
    }
    if (state.restore_relative_mouse) {
        state.restore_relative_mouse = false;
        if (auto* const platform = SDLRenderer::instance(); platform != nullptr) {
            platform->hide_cursor();
        }
    }
    MouseLocation location;
    gui::Point delta;
    locate_mouse_event(&location, const_cast<SDL_Event*>(&event), &delta);
    if (!location.for_main_window) {
        return;
    }
    auto const& window = state.window;
    if (!window.open) {
        return;
    }
    auto position = location.position;
    auto clamped = false;
    if (position.x < 0) {
        position.x = 0;
        clamped = true;
    }
    if (position.y < 0) {
        position.y = 0;
        clamped = true;
    }
    if (position.x >= window.back_buffer_size.width) {
        position.x = window.back_buffer_size.width - 1;
        clamped = true;
    }
    if (position.y >= window.back_buffer_size.height) {
        position.y = window.back_buffer_size.height - 1;
        clamped = true;
    }
    update_hidden_cursor(state, clamped);
    if (state.relative_mouse_mode) {
        if ((delta.x | delta.y) == 0) {
            return;
        }
        renderer_listener()->on_relative_mouse_move(&delta);
        return;
    }
    if (clamped) {
        return;
    }
    auto& captured = state.cursor_capture.position;
    if (position.x == captured.x && position.y == captured.y) {
        return;
    }
    captured = position;
    renderer_listener()->on_mouse_move(&position);
}

void process_primary_button_down(SDL_Event const& event) {
    auto& state = renderer_state();
    state.cursor_capture.primary_pressed = true;
    MouseLocation location;
    locate_mouse_event(&location, const_cast<SDL_Event*>(&event), nullptr);
    if (location.inside_view && location.for_main_window) {
        notify_clicks(event.button.clicks, MouseButton::left, &location.position);
    }
}

void process_primary_button_up(SDL_Event const& event) {
    auto& state = renderer_state();
    state.cursor_capture.primary_pressed = false;
    MouseLocation location;
    locate_mouse_event(&location, const_cast<SDL_Event*>(&event), nullptr);
    if ((!location.inside_view || !location.for_main_window) && !state.report_mouse_outside_window) {
        return;
    }
    renderer_listener()->on_mouse_click(MouseButton::left, gui::ButtonAction::released, &location.position);
}

void process_secondary_button_down(SDL_Event const& event) {
    auto& state = renderer_state();
    state.cursor_capture.secondary_pressed = true;
    MouseLocation location;
    locate_mouse_event(&location, const_cast<SDL_Event*>(&event), nullptr);
    state.cursor_capture.position = location.position;
    if (!location.inside_view || !location.for_main_window) {
        return;
    }
    notify_clicks(event.button.clicks, MouseButton::right, &location.position);
}

void process_tertiary_button_down(SDL_Event const& event) {
    auto& state = renderer_state();
    state.cursor_capture.tertiary_pressed = true;
    MouseLocation location;
    locate_mouse_event(&location, const_cast<SDL_Event*>(&event), nullptr);
    if (!location.inside_view || !location.for_main_window) {
        return;
    }
    notify_clicks(event.button.clicks, MouseButton::middle, &location.position);
}

void process_button_up(SDL_Event const& event, MouseButton button) {
    auto const& state = renderer_state();
    MouseLocation location;
    locate_mouse_event(&location, const_cast<SDL_Event*>(&event), nullptr);
    if (!location.inside_view && !state.report_mouse_outside_window) {
        return;
    }
    renderer_listener()->on_mouse_click(button, gui::ButtonAction::released, &location.position);
}

void process_secondary_button_up(SDL_Event const& event) {
    renderer_state().cursor_capture.secondary_pressed = false;
    process_button_up(event, MouseButton::right);
}

void process_tertiary_button_up(SDL_Event const& event) {
    renderer_state().cursor_capture.tertiary_pressed = false;
    process_button_up(event, MouseButton::middle);
}

void process_mouse_button(SDL_Event const& event) {
    auto const pressed = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    if (pressed) {
        SDL_CaptureMouse(true);
    }
    switch (event.button.button) {
    case SDL_BUTTON_LEFT:
        if (pressed) {
            process_primary_button_down(event);
        } else {
            process_primary_button_up(event);
        }
        break;
    case SDL_BUTTON_RIGHT:
        if (pressed) {
            process_secondary_button_down(event);
        } else {
            process_secondary_button_up(event);
        }
        break;
    case SDL_BUTTON_MIDDLE:
    case SDL_BUTTON_X1:
    case SDL_BUTTON_X2:
        if (pressed) {
            process_tertiary_button_down(event);
        } else {
            process_tertiary_button_up(event);
        }
        break;
    default:
        break;
    }
    if (!pressed && SDL_GetMouseState(nullptr, nullptr) == 0) {
        SDL_CaptureMouse(false);
    }
}

void process_scroll_wheel(SDL_MouseWheelEvent const& event) {
    if (!application_active) {
        return;
    }
    gui::WheelMotion const motion = {.delta = {.x = -event.x * gui::WheelMotion::UNITS_PER_NOTCH, .y = event.y * gui::WheelMotion::UNITS_PER_NOTCH},
                                     .flipped = event.direction == SDL_MOUSEWHEEL_FLIPPED};
    renderer_listener()->on_mouse_wheel(&motion, &renderer_state().cursor_capture.position);
}

void process_magnify(SDL_PinchFingerEvent const& event) {
    if (!application_active) {
        return;
    }
    auto const scale = sdl::window_pixel_scale(renderer_state().window);
    float x = 0;
    float y = 0;
    SDL_GetMouseState(&x, &y);
    gui::GestureMotion const gesture = {.position = {.x = static_cast<std::int32_t>(x * scale), .y = static_cast<std::int32_t>(y * scale)},
                                      .delta = event.scale - 1.0f};
    renderer_listener()->on_gesture(2, &gesture);
}

bool edit_shortcut_consumed(SDL_KeyboardEvent const& event) {
    if ((event.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) == 0 || (event.mod & (SDL_KMOD_SHIFT | SDL_KMOD_ALT)) != 0 || event.repeat) {
        return false;
    }
    auto can_message = RendererMessage::close_request;
    auto message = RendererMessage::close_request;
    switch (event.key) {
    case SDLK_X:
        can_message = RendererMessage::can_cut;
        message = RendererMessage::cut;
        break;
    case SDLK_C:
        can_message = RendererMessage::can_copy;
        message = RendererMessage::copy;
        break;
    case SDLK_V:
        can_message = RendererMessage::can_paste;
        message = RendererMessage::paste;
        break;
    case SDLK_A:
        can_message = RendererMessage::can_select_all;
        message = RendererMessage::select_all;
        break;
    default:
        return false;
    }
    if (!renderer_listener()->on_message(can_message, nullptr)) {
        return false;
    }
    renderer_listener()->on_message(message, nullptr);
    return true;
}

void process_keyboard(SDL_KeyboardEvent const& event) {
    auto const pressed = event.type == SDL_EVENT_KEY_DOWN;
    if (!window_receives_key_events(renderer_state().window)) {
        return;
    }
    if (is_modifier_scancode(event.scancode)) {
        update_modifier_keys(modifier_flags(event.mod));
        return;
    }
    if (pressed && edit_shortcut_consumed(event)) {
        return;
    }
    if (pressed && event.scancode == SDL_SCANCODE_BACKSPACE) {
        renderer_listener()->on_character(8);
    }
    auto const key_code = sdl::mac_key_code(event.scancode);
    if (!sdl::is_mapped_mac_key_code(key_code)) {
        return;
    }
    process_key_code(key_code, pressed);
}

void send_utf16_character(std::uint32_t code_point) {
    if (code_point < FIRST_SURROGATE_OFFSET) {
        renderer_listener()->on_character(code_point);
        return;
    }
    auto const offset = code_point - FIRST_SURROGATE_OFFSET;
    renderer_listener()->on_character(0xd800 + (offset >> surrogate_payload_bits));
    renderer_listener()->on_character(0xdc00 + (offset & surrogate_payload_mask));
}

std::uint32_t next_code_point(std::string_view text, std::size_t& index) {
    auto const lead = static_cast<std::uint8_t>(text[index]);
    std::size_t length = 1;
    std::uint32_t code_point = lead;
    if (lead >= 0xf0) {
        length = 4;
        code_point = lead & 0x07;
    } else if (lead >= 0xe0) {
        length = 3;
        code_point = lead & 0x0f;
    } else if (lead >= 0xc0) {
        length = 2;
        code_point = lead & 0x1f;
    }
    for (std::size_t offset = 1; offset < length && index + offset < text.size(); ++offset) {
        code_point = (code_point << 6) | (static_cast<std::uint8_t>(text[index + offset]) & 0x3f);
    }
    index += length;
    return code_point;
}

void process_text_input(SDL_TextInputEvent const& event) {
    if (!renderer_state().window.open || !application_active) {
        return;
    }
    if ((SDL_GetModState() & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0) {
        return;
    }
    std::string_view const text = event.text;
    for (std::size_t index = 0; index < text.size();) {
        send_utf16_character(next_code_point(text, index));
    }
}

void process_application_event(SDL_UserEvent const& event) {
    switch (static_cast<sdl::ApplicationEventSubtype>(event.code)) {
    case sdl::ApplicationEventSubtype::timer:
        sdl::PlatformTimer::fire(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(event.data2)));
        return;
    case sdl::ApplicationEventSubtype::wake_up:
        process_native_console_commands();
        return;
    case sdl::ApplicationEventSubtype::close_request:
        request_close();
        return;
    case sdl::ApplicationEventSubtype::message: {
        IntrusivePointer<RefObject> const message{static_cast<RefObject*>(event.data1)};
        if (message == nullptr) {
            return;
        }
        renderer_listener()->on_message(RendererMessage::custom_window_message, message.get());
        return;
    }
    }
}

}

void locate_mouse_event(MouseLocation* location, void* event_pointer, gui::Point* delta) {
    auto const& event = *static_cast<SDL_Event const*>(event_pointer);
    auto const& window = renderer_state().window;
    auto* const native = sdl::native_window(window);
    auto const point = mouse_point(event);
    location->for_main_window = native != nullptr && point.window_id == SDL_GetWindowID(native);
    if (native == nullptr) {
        location->inside_view = false;
        location->position = {};
        if (delta != nullptr) {
            *delta = {};
        }
        return;
    }
    int width = 0;
    int height = 0;
    SDL_GetWindowSize(native, &width, &height);
    auto const scale = sdl::window_pixel_scale(window);
    location->position.x = static_cast<std::int32_t>(static_cast<float>(point.x) * scale);
    location->position.y = static_cast<std::int32_t>(static_cast<float>(point.y) * scale);
    location->inside_view = point.x >= 0 && point.x < width && point.y >= 0 && point.y < height;
    if (delta != nullptr) {
        auto const delta_scale = static_cast<double>(System::stored_backing_scale_factor());
        delta->x = static_cast<std::int32_t>(static_cast<double>(point.relative_x) * delta_scale);
        delta->y = static_cast<std::int32_t>(static_cast<double>(point.relative_y) * delta_scale);
    }
}

void process_key_code(std::uint16_t key_code, bool pressed) {
    if (key_code > LAST_TRANSLATED_KEY_CODE) {
        return;
    }
    auto const key = static_cast<KeyCode>(System::key_translation_keys()[key_code]);
    if (key == KeyCode::none) {
        return;
    }
    std::int32_t const scan_code = System::key_translation_scan_codes()[key_code];
    auto action = KeyAction::released;
    if (pressed) {
        action = is_key_pressed(key) ? KeyAction::repeated : KeyAction::pressed;
        set_key_pressed(key, scan_code, true);
        if (key == KeyCode::q && is_key_pressed(KeyCode::command) && Renderer::instance() != nullptr) {
            if (renderer_state().message_depth != 0) {
                return;
            }
            quit_requested() = renderer_listener()->on_message(RendererMessage::close_request, nullptr);
            return;
        }
    } else {
        set_key_pressed(key, scan_code, false);
    }
    renderer_listener()->on_key(key, scan_code, action);
    if (!pressed) {
        return;
    }
    if (key == KeyCode::enter || key == KeyCode::return_key) {
        renderer_listener()->on_character(0xd);
        return;
    }
    if (key != KeyCode::tab) {
        return;
    }
    renderer_listener()->on_character(9);
}

void process_event(void* event_pointer) {
    auto const& event = *static_cast<SDL_Event const*>(event_pointer);
    if (event.type == sdl::application_event_type()) {
        process_application_event(event.user);
        return;
    }
    if (sdl::SDLNativeConsoleFrontEnd::process_event(event)) {
        return;
    }
    if (event.type >= SDL_EVENT_WINDOW_FIRST && event.type <= SDL_EVENT_WINDOW_LAST) {
        process_window_event(event.window);
        return;
    }
    switch (event.type) {
    case SDL_EVENT_QUIT:
        request_close();
        return;
    case SDL_EVENT_SYSTEM_THEME_CHANGED:
        renderer_listener()->on_message(RendererMessage::system_theme_changed, nullptr);
        return;
    case SDL_EVENT_MOUSE_MOTION:
        process_mouse_motion(event);
        return;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        process_mouse_button(event);
        return;
    case SDL_EVENT_MOUSE_WHEEL:
        process_scroll_wheel(event.wheel);
        return;
    case SDL_EVENT_PINCH_UPDATE:
        process_magnify(event.pinch);
        return;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        process_keyboard(event.key);
        return;
    case SDL_EVENT_TEXT_INPUT:
        process_text_input(event.text);
        return;
    case SDL_EVENT_GAMEPAD_ADDED:
    case SDL_EVENT_GAMEPAD_REMOVED:
        sdl::SDLControllerInput::process_event(event);
        return;
    case SDL_EVENT_DROP_FILE: {
        if (event.drop.data == nullptr) {
            return;
        }
        FilePath path;
        path.set_text(event.drop.data);
        renderer_listener()->on_message(RendererMessage::open_file, &path);
        return;
    }
    default:
        return;
    }
}

}
