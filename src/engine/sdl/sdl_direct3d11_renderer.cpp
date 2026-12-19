#include "engine/sdl/sdl_direct3d11_renderer.hpp"

#include "engine/abstract_input.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/sdl/present_hooks.hpp"
#include "engine/sdl/sdl_native.hpp"
#include "engine/sdl/sdl_renderer_shutdown.hpp"
#include "engine/sdl/sdl_renderer_state.hpp"
#include "engine/window_flags.hpp"

namespace engine::sdl {

DisplayMode SDLDirect3D11Renderer::get_desktop_display_mode() const {
    return SDLRenderer::get_desktop_display_mode();
}

DisplayMode SDLDirect3D11Renderer::get_current_display_mode() const {
    return SDLRenderer::get_current_display_mode();
}

bool SDLDirect3D11Renderer::init(RendererFeatures const* features, VirtualRealityDevice* display) {
    initialize_platform();
    return Direct3D11Renderer::init(features, display);
}

void SDLDirect3D11Renderer::deinit() {
    Direct3D11Renderer::deinit();
    deinitialize_platform();
}

bool SDLDirect3D11Renderer::create_window(char const* title, WindowMode mode, std::uint32_t const* flags_pointer, std::int64_t, bool,
                                          gui::Rect const* rectangle, std::uint8_t multisample_quality) {
    if (!can_create_window()) {
        return false;
    }
    destroy_window(false);
    leveled_log()(LogLevel::detail, "%s\n", "createWindow...");
    reset_window_state(title);
    auto const flags = *flags_pointer;
    auto vertical_sync_requested = (flags & 1) != 0;
    if (head_mounted_display() != nullptr) {
        vertical_sync_requested = false;
    }
    RendererContextLock const context_lock(this);
    reset_render_states();
    auto const failed = [this]() {
        destroy_window(false);
        return false;
    };
    if (!create_native_window(title, mode, flags, rectangle, 0)) {
        return failed();
    }
    auto& platform_window = renderer_state().window;
    window_fullscreen_mode() = platform_window.fullscreen_mode;
    initialize_native_window();
    auto* const window_handle_property =
        SDL_GetPointerProperty(SDL_GetWindowProperties(native_window(platform_window)), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    auto const depth_buffer = (flags & (WindowFlags::depth_buffer | WindowFlags::stencil_buffer)) != 0;
    if (!create_swap_chain(static_cast<HWND>(window_handle_property), &platform_window.back_buffer_size, vertical_sync_requested, depth_buffer,
                           multisample_quality)) {
        return failed();
    }
    mark_window_open();
    finish_window_creation(&platform_window.back_buffer_size);
    return true;
}

bool SDLDirect3D11Renderer::destroy_window(bool keep_context) {
    RendererContextLock const context_lock(this);
    release_window_objects();
    if (window_created) {
        if (!keep_context) {
            release_resources();
            deinitialize_renderer();
        }
        window_created = false;
    }
    release_swap_chain();
    if (renderer_state().window.open) {
        mark_window_closed();
        controller_input.reset();
    }
    destroy_native_window();
    window_fullscreen_mode() = FullscreenMode::windowed;
    return true;
}

void SDLDirect3D11Renderer::minimize_window() {
    if (auto* const window = native_window(renderer_state().window); window != nullptr) {
        SDL_MinimizeWindow(window);
    }
}

CreatedTimer SDLDirect3D11Renderer::create_timer(std::int32_t interval_milliseconds, TimerCallback callback) {
    return SDLRenderer::create_timer(interval_milliseconds, callback);
}

void SDLDirect3D11Renderer::wake_up() {
    SDLRenderer::wake_up();
}

void SDLDirect3D11Renderer::post_message(RefObject* message) {
    SDLRenderer::post_message(message);
}

void SDLDirect3D11Renderer::get_cursor_capture(CursorCapture* capture) const {
    SDLRenderer::get_cursor_capture(capture);
}

void SDLDirect3D11Renderer::set_cursor_position(gui::Point position) {
    SDLRenderer::set_cursor_position(position);
}

IntrusivePointer<gui::SystemCursor> SDLDirect3D11Renderer::create_system_cursor(gui::SystemCursorType type) {
    return SDLRenderer::create_system_cursor(type);
}

IntrusivePointer<gui::SystemCursor> SDLDirect3D11Renderer::create_image_cursor(engine::Bitmap const* bitmap, std::int32_t hot_spot_x,
                                                                              std::int32_t hot_spot_y) {
    return SDLRenderer::create_image_cursor(bitmap, hot_spot_x, hot_spot_y);
}

void SDLDirect3D11Renderer::set_cursor(RefObject* cursor) {
    SDLRenderer::set_cursor(cursor);
}

void SDLDirect3D11Renderer::show_cursor() {
    SDLRenderer::show_cursor();
}

void SDLDirect3D11Renderer::hide_cursor() {
    SDLRenderer::hide_cursor();
}

std::int32_t SDLDirect3D11Renderer::get_cursor_hide_count() const {
    return SDLRenderer::get_cursor_hide_count();
}

BackBufferSize SDLDirect3D11Renderer::get_back_buffer_size() const {
    return SDLRenderer::get_back_buffer_size();
}

void SDLDirect3D11Renderer::get_window_rectangle(gui::Rect* rectangle, WindowState* state) const {
    SDLRenderer::get_window_rectangle(rectangle, state);
}

void SDLDirect3D11Renderer::set_window_state(gui::Rect const* rectangle, WindowState state) {
    SDLRenderer::set_window_state(rectangle, state);
}

void SDLDirect3D11Renderer::set_title_suffix(char const* suffix) {
    SDLRenderer::set_title_suffix(suffix);
}

bool SDLDirect3D11Renderer::get_boolean(RendererBoolean type) const {
    if (auto const platform_value = platform_boolean(type); platform_value.has_value()) {
        return *platform_value;
    }
    return Direct3D11Renderer::get_boolean(type);
}

void SDLDirect3D11Renderer::set_boolean(RendererBoolean type, bool value) {
    SDLRenderer::set_boolean(type, value);
}

bool SDLDirect3D11Renderer::process_messages(bool wait) {
    return SDLRenderer::process_messages(wait);
}

void SDLDirect3D11Renderer::discard_mouse_moved_event() {
    SDLRenderer::discard_mouse_moved_event();
}

void SDLDirect3D11Renderer::post_close_request() {
    SDLRenderer::post_close_request();
}

std::int32_t SDLDirect3D11Renderer::run() {
    return SDLRenderer::run();
}

void SDLDirect3D11Renderer::quit(std::int32_t code) const {
    SDLRenderer::quit(code);
}

void SDLDirect3D11Renderer::create_controller_input() {
    controller_input = SDLRenderer::create_controller_input();
}

std::uint32_t SDLDirect3D11Renderer::pixel_color_under_cursor() {
    return screen_pixel_color_under_cursor();
}

void SDLDirect3D11Renderer::enumerate_display_modes() {
    Direct3D11Renderer::enumerate_display_modes();
}

void SDLDirect3D11Renderer::paint() {
    if (!window_created) {
        return;
    }
    auto const& size = renderer_state().window.back_buffer_size;
    if (size.width < 1 || size.height < 1) {
        return;
    }
    auto const& hooks = PresentHooks::instance();
    present_frame(hooks.before, hooks.after);
}

void SDLDirect3D11Renderer::on_activation_changed(bool active) {
    Direct3D11Renderer::on_activation_changed(active);
}

}
