#include "engine/sdl/sdl_renderer.hpp"

#include "engine/abstract_input.hpp"
#include "engine/allege.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/log_function.hpp"
#include "engine/fullscreen_mode.hpp"
#include "engine/ref_object.hpp"
#include "engine/renderer.hpp"
#include "engine/sdl/platform_timer.hpp"
#include "engine/sdl/sdl_cursor.hpp"
#include "engine/sdl/sdl_native.hpp"
#include "engine/sdl/sdl_renderer_state.hpp"
#include "engine/system.hpp"
#include "engine/thread.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace engine::sdl {

SDLRendererState& renderer_state() {
    static SDLRendererState state;
    return state;
}

bool& quit_requested() {
    static bool requested = false;
    return requested;
}

SDLRenderer*& SDLRenderer::instance() {
    static SDLRenderer* renderer = nullptr;
    return renderer;
}

SDLRenderer::SDLRenderer() {
    ASSERT(instance() == nullptr);
    desktop_display_mode = {};
    current_display_mode = {};
    instance() = this;
}

SDLRenderer::~SDLRenderer() {
    instance() = nullptr;
}

void SDLRenderer::on_activation_changed(bool) {}

void SDLRenderer::update_window_title() {
    auto& state = renderer_state();
    auto* const window = sdl::native_window(state.window);
    if (window == nullptr) {
        return;
    }
    std::string title;
    if (!state.title_suffix.empty()) {
        title = state.title_suffix;
        title.append(" - ");
        title.append(state.window_title.data(), state.window_title.size());
    } else {
        title = state.window_title;
    }
    if (state.document_edited) {
        title.insert(0, "*");
    }
    SDL_SetWindowTitle(window, title.c_str());
}

void SDLRenderer::center_cursor() {
    auto& state = renderer_state();
    auto& capture = state.cursor_capture;
    auto const& size = state.window.back_buffer_size;
    capture.position.x = size.width / 2;
    capture.position.y = size.height / 2;
    auto* const window = sdl::native_window(state.window);
    if (window == nullptr) {
        return;
    }
    auto const scale = sdl::window_pixel_scale(state.window);
    SDL_WarpMouseInWindow(window, static_cast<float>(capture.position.x) / scale, static_cast<float>(capture.position.y) / scale);
}

namespace {
constexpr std::int32_t INVISIBLE_CURSOR_EXTENT = 8;

constexpr std::int32_t CLOSED_HAND_EXTENT = 16;

constexpr std::array<std::string_view, CLOSED_HAND_EXTENT> CLOSED_HAND_SILHOUETTE = {
    "                ", "                ", "     11 11 11   ", "    1111111111  ", "    1111111111  ", "   11111111111  ",
    "   11111111111  ", "   11111111111  ", "    1111111111  ", "    1111111111  ", "     11111111   ", "     11111111   ",
    "      111111    ", "                ", "                ", "                ",
};

bool silhouette_filled(std::int32_t row, std::int32_t column) {
    if (row < 0 || column < 0 || row >= CLOSED_HAND_EXTENT || column >= CLOSED_HAND_EXTENT) {
        return false;
    }
    return CLOSED_HAND_SILHOUETTE[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)] == '1';
}

void* create_closed_hand_cursor() {
    std::array<std::uint32_t, CLOSED_HAND_EXTENT * CLOSED_HAND_EXTENT> pixels = {};
    for (std::int32_t row = 0; row < CLOSED_HAND_EXTENT; ++row) {
        for (std::int32_t column = 0; column < CLOSED_HAND_EXTENT; ++column) {
            auto& pixel = pixels[static_cast<std::size_t>(row * CLOSED_HAND_EXTENT + column)];
            if (silhouette_filled(row, column)) {
                pixel = UINT32_MAX;
                continue;
            }
            for (std::int32_t row_offset = -1; row_offset <= 1; ++row_offset) {
                for (std::int32_t column_offset = -1; column_offset <= 1; ++column_offset) {
                    if (silhouette_filled(row + row_offset, column + column_offset)) {
                        pixel = 0xff000000;
                    }
                }
            }
        }
    }
    auto* const surface = SDL_CreateSurfaceFrom(CLOSED_HAND_EXTENT, CLOSED_HAND_EXTENT, SDL_PIXELFORMAT_ARGB8888, pixels.data(),
                                                CLOSED_HAND_EXTENT * static_cast<int>(sizeof(std::uint32_t)));
    if (surface == nullptr) {
        return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
    }
    auto* const cursor = SDL_CreateColorCursor(surface, 8, 7);
    SDL_DestroySurface(surface);
    return cursor != nullptr ? cursor : SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
}
}

IntrusivePointer<gui::SystemCursor> SDLRenderer::create_system_cursor(gui::SystemCursorType type) {
    using gui::SystemCursorType;
    switch (type) {
    case SystemCursorType::wait:
        return IntrusivePointer<gui::SystemCursor>(new SDLCursor(type, nullptr, true));
    case SystemCursorType::horizontal_resize:
        return IntrusivePointer<gui::SystemCursor>(new SDLCursor(type, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_EW_RESIZE), false));
    case SystemCursorType::vertical_resize:
        return IntrusivePointer<gui::SystemCursor>(new SDLCursor(type, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NS_RESIZE), false));
    case SystemCursorType::diagonal_down_resize:
        return IntrusivePointer<gui::SystemCursor>(new SDLCursor(type, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NWSE_RESIZE), false));
    case SystemCursorType::diagonal_up_resize:
        return IntrusivePointer<gui::SystemCursor>(new SDLCursor(type, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NESW_RESIZE), false));
    case SystemCursorType::resize_all:
        return IntrusivePointer<gui::SystemCursor>(new SDLCursor(type, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_MOVE), false));
    case SystemCursorType::pointing_hand:
        return IntrusivePointer<gui::SystemCursor>(new SDLCursor(type, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER), false));
    case SystemCursorType::closed_hand:
        return IntrusivePointer<gui::SystemCursor>(new SDLCursor(type, create_closed_hand_cursor(), false));
    case SystemCursorType::crosshair:
        return IntrusivePointer<gui::SystemCursor>(new SDLCursor(type, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR), false));
    default:
        return IntrusivePointer<gui::SystemCursor>(new SDLCursor(type, SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT), false));
    }
}

IntrusivePointer<gui::SystemCursor> SDLRenderer::create_image_cursor(engine::Bitmap const* bitmap, std::int32_t hot_spot_x, std::int32_t hot_spot_y) {
    IntrusivePointer<gui::SystemCursor> result;
    if (bitmap == nullptr) {
        return result;
    }
    auto const width = bitmap->size.width;
    auto const height = bitmap->size.height;
    if (width < 1 || height < 1) {
        return result;
    }
    auto pixels = gui::SystemCursor::flipped_pixels(bitmap);
    auto* const surface = SDL_CreateSurfaceFrom(gui::CURSOR_EXTENT, gui::CURSOR_EXTENT, SDL_PIXELFORMAT_ABGR8888, pixels.data(),
                                                static_cast<int>(gui::cursor_row_bytes));
    auto* const native_cursor = surface == nullptr ? nullptr
                                                   : SDL_CreateColorCursor(surface, static_cast<int>(gui::SystemCursor::scaled_hot_spot(hot_spot_x, width)),
                                                                           static_cast<int>(gui::SystemCursor::scaled_hot_spot(hot_spot_y, height)));
    SDL_DestroySurface(surface);
    if (native_cursor == nullptr) {
        return result;
    }
    result = IntrusivePointer<gui::SystemCursor>(new SDLCursor(gui::SystemCursorType::image, native_cursor, false));
    return result;
}

void SDLRenderer::set_cursor(RefObject* cursor) {
    auto* const sdl_cursor = dynamic_cast<SDLCursor*>(cursor);
    auto& state = renderer_state();
    if (sdl_cursor == nullptr || !sdl_cursor->drawn_by_gui) {
        state.invisible_cursor_active = false;
        if (sdl_cursor == nullptr || sdl_cursor->native_cursor == nullptr) {
            SDL_SetCursor(SDL_GetDefaultCursor());
            return;
        }
        SDL_SetCursor(static_cast<SDL_Cursor*>(sdl_cursor->native_cursor));
        return;
    }
    if (state.invisible_cursor_active) {
        return;
    }
    if (state.invisible_cursor == nullptr) {
        std::array<std::uint8_t, INVISIBLE_CURSOR_EXTENT> const transparent = {};
        state.invisible_cursor = SDL_CreateCursor(transparent.data(), transparent.data(), INVISIBLE_CURSOR_EXTENT, INVISIBLE_CURSOR_EXTENT, 0, 0);
    }
    if (state.invisible_cursor != nullptr) {
        SDL_SetCursor(static_cast<SDL_Cursor*>(state.invisible_cursor));
    }
    state.invisible_cursor_active = true;
}

void SDLRenderer::set_cursor_position(gui::Point) {}

DisplayMode SDLRenderer::get_desktop_display_mode() const {
    return desktop_display_mode;
}

DisplayMode SDLRenderer::get_current_display_mode() const {
    return current_display_mode;
}

std::optional<bool> SDLRenderer::platform_boolean(RendererBoolean type) const {
    auto const& state = renderer_state();
    switch (type) {
    case RendererBoolean::screen_saver_allowed:
        return state.power_assertion == 0;
    case RendererBoolean::document_edited:
        return state.document_edited;
    case RendererBoolean::application_active:
        return application_active;
    case RendererBoolean::busy:
        return false;
    case RendererBoolean::fullscreen: {
        auto* const window = sdl::native_window(state.window);
        if (window == nullptr) {
            return false;
        }
        return (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
    }
    default:
        return std::nullopt;
    }
}

void SDLRenderer::set_boolean(RendererBoolean type, bool value) {
    auto& state = renderer_state();
    switch (type) {
    case RendererBoolean::screen_saver_allowed: {
        if (value) {
            if (state.power_assertion != 0) {
                SDL_EnableScreenSaver();
                state.power_assertion = 0;
            }
            return;
        }
        if (state.power_assertion != 0) {
            return;
        }
        SDL_DisableScreenSaver();
        state.power_assertion = 1;
        return;
    }
    case RendererBoolean::report_mouse_outside_window:
        state.report_mouse_outside_window = value;
        return;
    case RendererBoolean::document_edited:
        state.document_edited = value;
        update_window_title();
        return;
    case RendererBoolean::relative_mouse: {
        auto const active = state.relative_mouse_mode;
        if (value && !active) {
            state.window.saved_cursor_position = state.cursor_capture.position;
            center_cursor();
            SDL_SetWindowRelativeMouseMode(sdl::native_window(state.window), true);
            state.relative_mouse_mode = value;
            return;
        }
        if (value || !active) {
            state.relative_mouse_mode = value;
            return;
        }
        auto& window = state.window;
        auto* const native = sdl::native_window(window);
        SDL_SetWindowRelativeMouseMode(native, false);
        if (native != nullptr) {
            auto const scale = sdl::window_pixel_scale(window);
            SDL_WarpMouseInWindow(native, static_cast<float>(window.saved_cursor_position.x) / scale,
                                  static_cast<float>(window.saved_cursor_position.y) / scale);
        }
        state.cursor_capture.position = window.saved_cursor_position;
        state.relative_mouse_mode = value;
        return;
    }
    default:
        throw std::runtime_error("SDLRenderer::set_boolean unknown enum");
    }
}

void SDLRenderer::get_window_rectangle(gui::Rect* rectangle, WindowState* state) const {
    auto* const window = sdl::native_window(renderer_state().window);
    if (window == nullptr) {
        rectangle->x = 0;
        rectangle->y = 0;
        rectangle->width = static_cast<std::int32_t>(current_display_mode.width);
        rectangle->height = static_cast<std::int32_t>(current_display_mode.height);
        *state = WindowState::normal;
        return;
    }
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    SDL_GetWindowPosition(window, &x, &y);
    SDL_GetWindowSize(window, &width, &height);
    rectangle->x = x;
    rectangle->y = y;
    rectangle->width = width;
    rectangle->height = height;
    auto const flags = SDL_GetWindowFlags(window);
    if ((flags & SDL_WINDOW_MINIMIZED) != 0) {
        *state = WindowState::minimized;
        return;
    }
    *state = (flags & SDL_WINDOW_MAXIMIZED) != 0 ? WindowState::maximized : WindowState::normal;
}

void SDLRenderer::set_window_state(gui::Rect const* rectangle, WindowState state) {
    auto* const window = sdl::native_window(renderer_state().window);
    if (window == nullptr) {
        return;
    }
    auto const fullscreen_mode = window_fullscreen_mode();
    if (fullscreen_mode == FullscreenMode::native || fullscreen_mode == FullscreenMode::exclusive) {
        return;
    }
    if (state == WindowState::minimized) {
        SDL_MinimizeWindow(window);
        return;
    }
    if (state == WindowState::maximized) {
        SDL_MaximizeWindow(window);
        return;
    }
    SDL_SetWindowPosition(window, rectangle->x, rectangle->y);
    SDL_SetWindowSize(window, rectangle->width, rectangle->height);
    SDL_ShowWindow(window);
}

void SDLRenderer::get_cursor_capture(CursorCapture* capture) const {
    *capture = renderer_state().cursor_capture;
}

BackBufferSize SDLRenderer::get_back_buffer_size() const {
    return renderer_state().window.back_buffer_size;
}

std::unique_ptr<AbstractInput> SDLRenderer::create_controller_input() {
    return std::make_unique<SDLControllerInput>();
}

std::int32_t SDLRenderer::get_cursor_hide_count() const {
    return renderer_state().cursor_hide_count;
}

void SDLRenderer::show_cursor() {
    auto& state = renderer_state();
    --state.cursor_hide_count;
    if (state.cursor_hide_count != 0) {
        return;
    }
    if (!state.cursor_hidden) {
        return;
    }
    SDL_ShowCursor();
    state.cursor_hidden = false;
}

void SDLRenderer::hide_cursor() {
    auto& state = renderer_state();
    if (state.cursor_hide_count != 0) {
        ++state.cursor_hide_count;
        return;
    }
    if (state.cursor_hidden) {
        state.cursor_hide_count = 1;
        return;
    }
    SDL_HideCursor();
    state.cursor_hidden = true;
    ++state.cursor_hide_count;
}

void SDLRenderer::wake_up() {
    sdl::post_application_event(sdl::ApplicationEventSubtype::wake_up, nullptr, 0);
}

void SDLRenderer::post_message(RefObject* message) {
    if (message == nullptr) {
        return;
    }
    sdl::post_application_event(sdl::ApplicationEventSubtype::message, IntrusivePointer<RefObject>::retained(message).release_ownership(), 0);
}

void SDLRenderer::post_close_request() {
    sdl::post_application_event(sdl::ApplicationEventSubtype::close_request, nullptr, 0);
}

void SDLRenderer::discard_mouse_moved_event() {
    SDL_FlushEvent(SDL_EVENT_MOUSE_MOTION);
}

void SDLRenderer::quit(std::int32_t code) const {
    renderer_state().exit_code = code;
    quit_requested() = true;
}

void SDLRenderer::set_title_suffix(char const* suffix) {
    renderer_state().title_suffix.assign(suffix);
    update_window_title();
}

CreatedTimer SDLRenderer::create_timer(std::int32_t interval_milliseconds, TimerCallback callback) {
    if (callback == nullptr) {
        return CreatedTimer();
    }
    return CreatedTimer(new PlatformTimer(callback, static_cast<std::uint32_t>(interval_milliseconds)));
}

void SDLRenderer::initialize_platform() {
    auto& state = renderer_state();
    application_hidden = false;
    quit_requested() = false;
    state.message_depth = 0;
    if (state.power_assertion != 0) {
        SDL_EnableScreenSaver();
        state.power_assertion = 0;
    }
    float scale = 1;
    log_at_level(LogLevel::detail)("Retina Scale Factor: %f\n", static_cast<double>(System::stored_backing_scale_factor()));
    leveled_log()(LogLevel::detail, "%s", "Compute Desktop DisplayMode...\n");
    compute_desktop_display_mode(&desktop_display_mode, &scale);
    {
        auto const text = display_mode_text(desktop_display_mode);
        log_at_level(LogLevel::detail)("Desktop Display Mode: %s\n", text.c_str());
    }
    log_at_level(LogLevel::detail)("HiDPI Scale Factor: %f\n", static_cast<double>(scale));
    current_display_mode = desktop_display_mode;
    auto const previous_display = state.window.display;
    state.window = {};
    state.window.display = previous_display;
}

void SDLRenderer::deinitialize_platform() {
    auto& state = renderer_state();
    if (state.invisible_cursor != nullptr) {
        SDL_DestroyCursor(static_cast<SDL_Cursor*>(state.invisible_cursor));
        state.invisible_cursor = nullptr;
    }
    if (state.power_assertion != 0) {
        SDL_EnableScreenSaver();
        state.power_assertion = 0;
    }
}

}
