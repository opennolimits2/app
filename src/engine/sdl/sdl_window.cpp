#include "engine/fullscreen_mode.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer.hpp"
#include "engine/sdl/sdl_native.hpp"
#include "engine/sdl/sdl_renderer.hpp"
#include "engine/sdl/sdl_renderer_state.hpp"
#include "engine/system.hpp"
#include "engine/window_flags.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>

namespace engine::sdl {

float window_pixel_scale(NativeWindow const& window) {
    auto* const native = native_window(window);
    if (native == nullptr) {
        return 1.0f;
    }
    int window_width = 0;
    int window_height = 0;
    int drawable_width = 0;
    int drawable_height = 0;
    SDL_GetWindowSize(native, &window_width, &window_height);
    SDL_GetWindowSizeInPixels(native, &drawable_width, &drawable_height);
    if (window_width <= 0 || drawable_width <= 0) {
        return 1.0f;
    }
    return static_cast<float>(drawable_width) / static_cast<float>(window_width);
}

std::vector<SDL_DisplayID> display_identifiers() {
    int count = 0;
    std::unique_ptr<SDL_DisplayID, decltype(&SDL_free)> const displays(SDL_GetDisplays(&count), &SDL_free);
    if (displays == nullptr) {
        return {};
    }
    return {displays.get(), displays.get() + count};
}

SDL_DisplayID display_identifier_at(int index) {
    auto const displays = display_identifiers();
    if (index < 0 || static_cast<std::size_t>(index) >= displays.size()) {
        return SDL_GetPrimaryDisplay();
    }
    return displays[static_cast<std::size_t>(index)];
}

int display_index(SDL_DisplayID identifier) {
    auto const displays = display_identifiers();
    auto const found = std::find(displays.begin(), displays.end(), identifier);
    return found == displays.end() ? -1 : static_cast<int>(found - displays.begin());
}

int active_display_index() {
    auto const& window = renderer_state().window;
    if (auto* const native = native_window(window); native != nullptr) {
        if (auto const index = display_index(SDL_GetDisplayForWindow(native)); index >= 0) {
            return index;
        }
    }
    return static_cast<int>(window.display);
}

int display_containing_rectangle(gui::Rect const& rectangle) {
    auto const center_x = rectangle.x + rectangle.width / 2;
    auto const center_y = rectangle.y + rectangle.height / 2;
    auto const displays = display_identifiers();
    for (std::size_t index = 0; index < displays.size(); ++index) {
        SDL_Rect bounds;
        if (!SDL_GetDisplayBounds(displays[index], &bounds)) {
            continue;
        }
        if (center_x >= bounds.x && center_x < bounds.x + bounds.w && center_y >= bounds.y && center_y < bounds.y + bounds.h) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

float desktop_pixel_scale(int display) {
    auto const* const desktop = SDL_GetDesktopDisplayMode(display_identifier_at(display));
    return desktop == nullptr ? 1.0f : desktop->pixel_density;
}

float window_display_scale(NativeWindow const& window) {
    auto* const native = native_window(window);
    if (native == nullptr) {
        return 1.0f;
    }
    auto const scale = SDL_GetWindowDisplayScale(native);
    return scale > 0.0f ? scale : 1.0f;
}

float desktop_display_scale(int display) {
    auto const scale = SDL_GetDisplayContentScale(display_identifier_at(display));
    return scale > 0.0f ? scale : 1.0f;
}

BackBufferSize drawable_size(NativeWindow const& window) {
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(native_window(window), &width, &height);
    return {.width = width, .height = height};
}

}

namespace engine::sdl {

namespace {

constexpr std::int64_t maximum_mode_extent = 0x7ffffffe;
constexpr std::uint32_t DEFAULT_MODE_WIDTH = 1280;
constexpr std::uint32_t DEFAULT_MODE_HEIGHT = 720;

DisplayMode to_display_mode(SDL_DisplayMode const& mode) {
    return {.width = static_cast<std::uint32_t>(mode.w),
            .height = static_cast<std::uint32_t>(mode.h),
            .bits_per_pixel = static_cast<std::uint32_t>(SDL_BITSPERPIXEL(mode.format)),
            .refresh_rate_numerator = static_cast<std::uint32_t>(std::lround(mode.refresh_rate)),
            .refresh_rate_denominator = 1,
            .flags = {}};
}

}

bool SDLRenderer::compute_desktop_display_mode(DisplayMode* mode, float* scale) {
    if (scale != nullptr) {
        *scale = 1;
    }
    auto const display = sdl::active_display_index();
    auto const* const desktop = SDL_GetDesktopDisplayMode(sdl::display_identifier_at(display));
    if (desktop == nullptr) {
        std::fprintf(stderr, "SDL_GetDesktopDisplayMode failed: %s\n", SDL_GetError());
        return false;
    }
    *mode = to_display_mode(*desktop);
    mode->refresh_rate_numerator = 0;
    auto const pixel_scale = sdl::desktop_pixel_scale(display);
    mode->width = static_cast<std::uint32_t>(std::lround(static_cast<float>(desktop->w) * pixel_scale));
    mode->height = static_cast<std::uint32_t>(std::lround(static_cast<float>(desktop->h) * pixel_scale));
    if (scale != nullptr) {
        *scale = pixel_scale;
    }
    return true;
}

void SDLRenderer::enumerate_display_modes() {
    auto& modes = display_modes();
    modes.clear();
    auto const display = sdl::display_identifier_at(sdl::active_display_index());
    int count = 0;
    std::unique_ptr<SDL_DisplayMode*, decltype(&SDL_free)> const listed(SDL_GetFullscreenDisplayModes(display, &count), &SDL_free);
    auto const* const desktop = SDL_GetDesktopDisplayMode(display);
    if (listed == nullptr || count < 1 || desktop == nullptr) {
        log_error("FATAL ERROR: no fullscreen modes found CODE: 0\n");
        return;
    }
    for (std::int32_t index = 0; index < count; ++index) {
        auto const& mode = *listed.get()[index];
        auto display_mode = to_display_mode(mode);
        if (display_mode.width - 1 > static_cast<std::uint64_t>(maximum_mode_extent - 1) || display_mode.height < 1 ||
            display_mode.height > maximum_mode_extent) {
            continue;
        }
        if (mode.w == desktop->w && mode.h == desktop->h && mode.format == desktop->format && mode.refresh_rate == desktop->refresh_rate) {
            auto const text = display_mode_text(display_mode);
            log_at_level(LogLevel::system)("Native display mode: %s\n", text.c_str());
            display_mode.flags |= DisplayModeFlag::native;
        }
        modes.push_back(display_mode);
    }
    if (modes.empty()) {
        return;
    }
    std::int32_t best = -1;
    std::int32_t position = 0;
    for (auto const& mode : modes) {
        if (mode.width == DEFAULT_MODE_WIDTH && mode.height == DEFAULT_MODE_HEIGHT) {
            return;
        }
        if (mode.bits_per_pixel == 32 && static_cast<std::int32_t>(mode.height) > static_cast<std::int32_t>(DEFAULT_MODE_HEIGHT - 1) &&
            static_cast<std::int32_t>(mode.width) > static_cast<std::int32_t>(DEFAULT_MODE_WIDTH - 1)) {
            best = position;
        }
        ++position;
    }
    if (best < 0) {
        return;
    }
    auto const& base = modes[static_cast<std::uint32_t>(best)];
    DisplayMode const default_mode = {.width = DEFAULT_MODE_WIDTH,
                                      .height = DEFAULT_MODE_HEIGHT,
                                      .bits_per_pixel = base.bits_per_pixel,
                                      .refresh_rate_numerator = base.refresh_rate_numerator,
                                      .refresh_rate_denominator = base.refresh_rate_denominator,
                                      .flags = DisplayModeFlag::default_mode};
    modes.push_back(default_mode);
}

void SDLRenderer::refresh_display() {
    auto& window = renderer_state().window;
    window.display = static_cast<std::uint32_t>(std::max(sdl::active_display_index(), 0));
    compute_desktop_display_mode(&desktop_display_mode, nullptr);
    if (window.fullscreen_mode != FullscreenMode::exclusive) {
        current_display_mode = desktop_display_mode;
    }
    if (System::backing_scale_enabled() != 0) {
        System::stored_backing_scale_factor() = sdl::window_pixel_scale(window);
    }
    System::display_scale_factor() = sdl::window_display_scale(window);
}

void SDLRenderer::reset_window_state(char const* title) {
    auto& state = renderer_state();
    state.window_created_before = true;
    state.window.fullscreen_mode = FullscreenMode::windowed;
    state.window_drag_active = false;
    state.report_mouse_outside_window = false;
    state.restore_relative_mouse = false;
    state.cursor_hidden = false;
    state.relative_mouse_mode = false;
    state.cursor_warped = false;
    state.cursor_hide_count = 0;
    state.cursor_capture = {};
    state.window_title.assign(title);
    state.title_suffix.clear();
    state.document_edited = false;
}

bool SDLRenderer::create_native_window(char const* title, WindowMode mode, std::uint32_t flags, gui::Rect const* rectangle,
                                       std::uint64_t graphics_window_flags) {
    auto& window = renderer_state().window;
    auto const not_fullscreen = mode != WindowMode::fullscreen;
    auto const without_head_mounted = head_mounted_display() == nullptr;
    SDL_WindowFlags window_flags = graphics_window_flags | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    auto const containing_display = sdl::display_containing_rectangle(*rectangle);
    auto const target_display = containing_display >= 0 ? containing_display : static_cast<int>(window.display);
    auto const target_identifier = sdl::display_identifier_at(target_display);
    auto x = static_cast<int>(SDL_WINDOWPOS_UNDEFINED_DISPLAY(target_identifier));
    auto y = static_cast<int>(SDL_WINDOWPOS_UNDEFINED_DISPLAY(target_identifier));
    int width = static_cast<int>(DEFAULT_MODE_WIDTH);
    int height = static_cast<int>(DEFAULT_MODE_HEIGHT);
    if (not_fullscreen && without_head_mounted) {
        if ((flags & WindowFlags::resizable) != 0) {
            window_flags |= SDL_WINDOW_RESIZABLE;
        }
        if ((flags & WindowFlags::default_placement) != 0) {
            x = static_cast<int>(SDL_WINDOWPOS_CENTERED_DISPLAY(target_identifier));
            y = static_cast<int>(SDL_WINDOWPOS_CENTERED_DISPLAY(target_identifier));
        } else if (containing_display >= 0) {
            x = rectangle->x;
            y = rectangle->y;
        }
        width = rectangle->width;
        height = rectangle->height;
    } else {
        window_flags |= SDL_WINDOW_RESIZABLE | SDL_WINDOW_FULLSCREEN;
        window.fullscreen_mode = FullscreenMode::native;
    }
    leveled_log()(LogLevel::detail, "%s", "Creating window...\n");
    auto const properties = SDL_CreateProperties();
    SDL_SetStringProperty(properties, SDL_PROP_WINDOW_CREATE_TITLE_STRING, title);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_X_NUMBER, x);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_Y_NUMBER, y);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, width);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, height);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER, static_cast<Sint64>(window_flags));
    auto* const native = SDL_CreateWindowWithProperties(properties);
    SDL_DestroyProperties(properties);
    if (native == nullptr) {
        log_at_level(LogLevel::error)("Cannot create window: %s\n", SDL_GetError());
        return false;
    }
    window.window = native;
    window.display = static_cast<std::uint32_t>(std::max(sdl::display_index(SDL_GetDisplayForWindow(native)), 0));
    return true;
}

void SDLRenderer::initialize_native_window() {
    auto& window = renderer_state().window;
    window.back_buffer_size = sdl::drawable_size(window);
    if (System::backing_scale_enabled() != 0) {
        System::stored_backing_scale_factor() = sdl::window_pixel_scale(window);
    }
    System::display_scale_factor() = sdl::window_display_scale(window);
    SDL_StartTextInput(sdl::native_window(window));
}

void SDLRenderer::mark_window_open() {
    auto& window = renderer_state().window;
    window.open = true;
    renderer_ready = true;
    window_fullscreen_mode() = window.fullscreen_mode;
}

void SDLRenderer::mark_window_closed() {
    renderer_state().window.open = false;
    renderer_ready = false;
}

void SDLRenderer::destroy_native_window() {
    auto& window = renderer_state().window;
    window.fullscreen_mode = FullscreenMode::windowed;
    if (window.window != nullptr) {
        leveled_log()(LogLevel::detail, "%s", "Release window...\n");
        SDL_StopTextInput(sdl::native_window(window));
        SDL_SetWindowRelativeMouseMode(sdl::native_window(window), false);
        SDL_DestroyWindow(sdl::native_window(window));
        window.window = nullptr;
    }
    window.window_delegate = nullptr;
    window.back_buffer_size = {};
}

}
