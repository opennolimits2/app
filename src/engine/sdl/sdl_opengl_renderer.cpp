#include "engine/sdl/sdl_opengl_renderer.hpp"

#include "engine/abstract_input.hpp"
#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/log_function.hpp"
#include "engine/opengl/default_framebuffer.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_tools.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/sdl/present_hooks.hpp"
#include "engine/sdl/sdl_default_framebuffer.hpp"
#include "engine/sdl/sdl_native.hpp"
#include "engine/sdl/sdl_renderer_shutdown.hpp"
#include "engine/sdl/sdl_renderer_state.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace engine::sdl {

void SDLOpenGLRenderer::swap_window_buffers() {
    for (auto hook : PresentHooks::instance().before) {
        hook();
    }
    auto const bindings = present_default_framebuffer();
    SDL_GL_SwapWindow(native_window(renderer_state().window));
    bindings.restore();
    for (auto hook : PresentHooks::instance().after) {
        hook();
    }
}

namespace {
constexpr float BYTE_RANGE = 255.0f;
}

void SDLOpenGLRenderer::minimize_window() {}

SDLOpenGLRenderer::SDLOpenGLRenderer() {
    context.renderer = this;
}

void SDLOpenGLRenderer::paint() {
    if (opengl_window.context == nullptr) {
        return;
    }
    render_frame(!context_needs_locking ? nullptr : head_mounted_display());
}

RendererContext* SDLOpenGLRenderer::get_context(bool* needs_lock) const {
    auto locking = context_needs_locking;
    if (locking) {
        locking = opengl_window.context != nullptr;
    }
    *needs_lock = locking;
    return &context;
}

DisplayMode SDLOpenGLRenderer::get_desktop_display_mode() const {
    return SDLRenderer::get_desktop_display_mode();
}

DisplayMode SDLOpenGLRenderer::get_current_display_mode() const {
    return SDLRenderer::get_current_display_mode();
}

bool SDLOpenGLRenderer::get_boolean(RendererBoolean type) const {
    if (auto const platform_value = platform_boolean(type); platform_value.has_value()) {
        return *platform_value;
    }
    if (type == RendererBoolean::multisampling) {
        return opengl_window.multisample_mode >= 1 && opengl_window.multisample_mode <= 254;
    }
    return OpenGLRenderer::get_boolean(type);
}

void SDLOpenGLRenderer::set_boolean(RendererBoolean type, bool value) {
    SDLRenderer::set_boolean(type, value);
}

void SDLOpenGLRenderer::get_integer(RendererInteger type, std::int32_t* value) const {
    auto const& modes = multisample_modes;
    if (type == RendererInteger::multisample_mode) {
        *value = opengl_window.multisample_mode;
        return;
    }
    if (type == RendererInteger::multisample_samples) {
        ASSERT(!modes.empty() && modes.front() == 0);
        auto const index = *value;
        auto const count = static_cast<std::int32_t>(modes.size());
        if (index < 0 || index >= count) {
            *value = 0;
            return;
        }
        *value = modes[static_cast<std::size_t>(index)];
        return;
    }
    if (type == RendererInteger::multisample_mode_count) {
        *value = static_cast<std::int32_t>(modes.size());
        return;
    }
    OpenGLRenderer::get_integer(type, value);
}

void SDLOpenGLRenderer::get_vector(RendererVector type, float* value) const {
    if (type != RendererVector::window_background_color) {
        OpenGLRenderer::get_vector(type, value);
        return;
    }
    std::array<float, 4> const clear_color = {0, 0, 0, 1};
    std::ranges::copy(clear_color, value);
}

void SDLOpenGLRenderer::get_window_rectangle(gui::Rect* rectangle, WindowState* state) const {
    SDLRenderer::get_window_rectangle(rectangle, state);
}

void SDLOpenGLRenderer::set_window_state(gui::Rect const* rectangle, WindowState state) {
    SDLRenderer::set_window_state(rectangle, state);
}

void SDLOpenGLRenderer::get_cursor_capture(CursorCapture* capture) const {
    SDLRenderer::get_cursor_capture(capture);
}

void SDLOpenGLRenderer::set_cursor_position(gui::Point position) {
    SDLRenderer::set_cursor_position(position);
}

IntrusivePointer<gui::SystemCursor> SDLOpenGLRenderer::create_system_cursor(gui::SystemCursorType type) {
    return SDLRenderer::create_system_cursor(type);
}

IntrusivePointer<gui::SystemCursor> SDLOpenGLRenderer::create_image_cursor(engine::Bitmap const* bitmap, std::int32_t hot_spot_x,
                                                                          std::int32_t hot_spot_y) {
    return SDLRenderer::create_image_cursor(bitmap, hot_spot_x, hot_spot_y);
}

void SDLOpenGLRenderer::set_cursor(RefObject* cursor) {
    SDLRenderer::set_cursor(cursor);
}

void SDLOpenGLRenderer::show_cursor() {
    SDLRenderer::show_cursor();
}

void SDLOpenGLRenderer::hide_cursor() {
    SDLRenderer::hide_cursor();
}

std::int32_t SDLOpenGLRenderer::get_cursor_hide_count() const {
    return SDLRenderer::get_cursor_hide_count();
}

BackBufferSize SDLOpenGLRenderer::get_back_buffer_size() const {
    return SDLRenderer::get_back_buffer_size();
}

void SDLOpenGLRenderer::set_title_suffix(char const* suffix) {
    SDLRenderer::set_title_suffix(suffix);
}

bool SDLOpenGLRenderer::process_messages(bool wait) {
    return SDLRenderer::process_messages(wait);
}

void SDLOpenGLRenderer::discard_mouse_moved_event() {
    SDLRenderer::discard_mouse_moved_event();
}

void SDLOpenGLRenderer::post_close_request() {
    SDLRenderer::post_close_request();
}

std::int32_t SDLOpenGLRenderer::run() {
    return SDLRenderer::run();
}

void SDLOpenGLRenderer::quit(std::int32_t code) const {
    SDLRenderer::quit(code);
}

void SDLOpenGLRenderer::wake_up() {
    SDLRenderer::wake_up();
}

void SDLOpenGLRenderer::post_message(RefObject* message) {
    SDLRenderer::post_message(message);
}

CreatedTimer SDLOpenGLRenderer::create_timer(std::int32_t interval_milliseconds, TimerCallback callback) {
    return SDLRenderer::create_timer(interval_milliseconds, callback);
}

void SDLOpenGLRenderer::create_controller_input() {
    controller_input = SDLRenderer::create_controller_input();
}

void SDLOpenGLRenderer::enumerate_display_modes() {
    SDLRenderer::enumerate_display_modes();
}

void SDLOpenGLRenderer::get_name(RendererName type, std::string* name) const {
    OpenGLRenderer::get_name(type, name);
}

std::uint32_t SDLOpenGLRenderer::pixel_color_under_cursor() {
    PackedColor color = {.channels = 0xff000000};
    auto const& window = renderer_state().window;
    auto* const native = sdl::native_window(window);
    if (native == nullptr || window.open == 0 || SDL_GetMouseFocus() != native) {
        return color.channels;
    }
    float x = 0;
    float y = 0;
    SDL_GetMouseState(&x, &y);
    auto const scale = sdl::window_pixel_scale(window);
    auto const column = static_cast<std::int32_t>(x * scale);
    auto const row = window.back_buffer_size.height - 1 - static_cast<std::int32_t>(y * scale);
    if (column < 0 || row < 0 || column >= window.back_buffer_size.width) {
        return color.channels;
    }
    std::array<std::uint8_t, 4> pixel = {};
    opengl::read_pixels(column, row, 1, 1, 0x1908, GL_UNSIGNED_BYTE, pixel.data());
    color.set_red_fraction(static_cast<float>(pixel[0]) / BYTE_RANGE);
    color.set_green_fraction(static_cast<float>(pixel[1]) / BYTE_RANGE);
    color.set_blue_fraction(static_cast<float>(pixel[2]) / BYTE_RANGE);
    color.set_alpha(0xff);
    return color.channels;
}

namespace {
constexpr std::array<std::string_view, 6> SOFTWARE_RENDERER_MARKERS = {"llvmpipe",  "softpipe",   "swrast",
                                                                       "Software Rasterizer", "SwiftShader", "Basic Render Driver"};
}

opengl::OpenGLRendererClass SDLOpenGLRenderer::renderer_class_of_context_version(std::int32_t major_version, std::int32_t minor_version) {
    if (major_version > 4 || (major_version == 4 && minor_version >= 4)) {
        return opengl::OpenGLRendererClass::opengl_4_4;
    }
    if (major_version == 4 && minor_version >= 1) {
        return opengl::OpenGLRendererClass::opengl_4_1;
    }
    if (major_version == 4) {
        return opengl::OpenGLRendererClass::opengl_4_0;
    }
    return opengl::OpenGLRendererClass::opengl_3_3;
}

void SDLOpenGLRenderer::deinit() {
    OpenGLRenderer::deinit();
    deinitialize_platform();
}

std::uint32_t SDLOpenGLRenderer::gpu_processing_flags() const {
    auto const* const text = reinterpret_cast<char const*>(glGetString(GL_RENDERER));
    if (text == nullptr) {
        return 0;
    }
    std::string_view const renderer = text;
    auto const software = std::any_of(SOFTWARE_RENDERER_MARKERS.begin(), SOFTWARE_RENDERER_MARKERS.end(),
                                      [&](std::string_view marker) { return renderer.find(marker) != std::string_view::npos; });
    return software ? 0 : 3;
}

bool SDLOpenGLRenderer::init(RendererFeatures const* features, VirtualRealityDevice* display) {
    leveled_log()(LogLevel::detail, "%s", "SDLOpenGLRenderer::init...\n");
    initialize_platform();
    opengl_window = {};
    auto const initialized = OpenGLRenderer::init(features, display);
    if (initialized) {
        renderer_class = opengl::OpenGLRendererClass::opengl_3_3;
    }
    leveled_log()(LogLevel::detail, "%s", initialized ? "...success\n" : "...failed\n");
    return initialized;
}

bool SDLOpenGLRenderer::destroy_window(bool keep_context) {
    leveled_log()(LogLevel::detail, "%s", "destroyWindow...\n");
    RendererContextLock const context_lock(this);
    if (context_needs_locking) {
        auto* const display = head_mounted_display();
        if (display != nullptr) {
            display->release_context();
        }
        context_needs_locking = false;
    }
    auto& platform_window = renderer_state().window;
    if (platform_window.open) {
        if (!keep_context) {
            release_resources();
            deinitialize_renderer();
            glFinish();
        }
        destroy_device_objects();
        mark_window_closed();
        controller_input.reset();
    }
    auto const remaining = std::atomic_ref{renderer_object_count()}.load(std::memory_order_acquire);
    if (remaining != 0) {
        log_at_level(LogLevel::detail)("Still contains renderer objects: %d\n", remaining);
    }
    auto& window = opengl_window;
    if (window.context != nullptr) {
        sdl::release_default_framebuffer();
        SDL_GL_MakeCurrent(sdl::native_window(platform_window), nullptr);
        SDL_GL_DestroyContext(static_cast<SDL_GLContext>(window.context));
        window.context = nullptr;
    }
    destroy_native_window();
    window.accelerated = false;
    window.stencil_size = 0;
    window.multisample_supported = false;
    window.multisample_enabled = false;
    window.multisample_mode = 0;
    window.multisample_samples = 0;
    leveled_log()(LogLevel::detail, "%s", "...success\n");
    return true;
}

}
