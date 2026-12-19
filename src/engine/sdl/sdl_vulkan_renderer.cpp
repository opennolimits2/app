#include "engine/sdl/sdl_vulkan_renderer.hpp"

#include "engine/abstract_input.hpp"
#include "engine/color.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/sdl/present_hooks.hpp"
#include "engine/sdl/sdl_native.hpp"
#include "engine/sdl/sdl_renderer_shutdown.hpp"
#include "engine/sdl/sdl_renderer_state.hpp"
#include "engine/sdl/sdl_vulkan_platform.hpp"
#include "engine/vulkan/vulkan_not_implemented.hpp"
#include "engine/vulkan/vulkan_read_color_pixels_cache.hpp"
#include "engine/window_flags.hpp"

#include <SDL3/SDL_vulkan.h>

#include <array>
#include <memory>

namespace engine::sdl {

RendererProbe SDLVulkanRenderer::probe() {
    SDLVulkanPlatform const platform;
    if (!platform.loaded()) {
        return {.backend = RendererBackend::vulkan, .reason = "no Vulkan loader"};
    }
    return VulkanRenderer::probe(platform);
}

SDLVulkanRenderer::SDLVulkanRenderer() : VulkanRenderer(std::make_unique<SDLVulkanPlatform>()) {}

DisplayMode SDLVulkanRenderer::get_desktop_display_mode() const {
    return SDLRenderer::get_desktop_display_mode();
}

DisplayMode SDLVulkanRenderer::get_current_display_mode() const {
    return SDLRenderer::get_current_display_mode();
}

bool SDLVulkanRenderer::init(RendererFeatures const* features, VirtualRealityDevice* display) {
    initialize_platform();
    return VulkanRenderer::init(features, display);
}

void SDLVulkanRenderer::deinit() {
    VulkanRenderer::deinit();
    deinitialize_platform();
}

bool SDLVulkanRenderer::create_window(char const* title, WindowMode mode, std::uint32_t const* flags_pointer, std::int64_t, bool,
                                      gui::Rect const* rectangle, std::uint8_t multisample_quality) {
    if (!can_create_window()) {
        return false;
    }
    if (multisample_quality != 0) {
        vulkan::VulkanNotImplemented::report("window multisampling, rendering with one sample");
    }
    destroy_window(false);
    leveled_log()(LogLevel::detail, "%s\n", "createWindow...");
    reset_window_state(title);
    auto const flags = *flags_pointer;
    auto const vertical_sync_requested = (flags & 1) != 0 && head_mounted_display() == nullptr;
    RendererContextLock const context_lock(this);
    auto const failed = [this]() {
        destroy_window(false);
        return false;
    };
    if (!create_native_window(title, mode, flags, rectangle, SDL_WINDOW_VULKAN)) {
        return failed();
    }
    auto& platform_window = renderer_state().window;
    window_fullscreen_mode() = platform_window.fullscreen_mode;
    initialize_native_window();
    VkSurfaceKHR surface_handle = VK_NULL_HANDLE;
    if (!SDL_Vulkan_CreateSurface(native_window(platform_window), instance_handle(), nullptr, &surface_handle)) {
        log_error("Cannot create Vulkan surface: %s\n", SDL_GetError());
        return failed();
    }
    auto const depth_buffer = (flags & (WindowFlags::depth_buffer | WindowFlags::stencil_buffer)) != 0;
    if (!create_swapchain(surface_handle, &platform_window.back_buffer_size, vertical_sync_requested, depth_buffer)) {
        return failed();
    }
    mark_window_open();
    finish_window_creation(&platform_window.back_buffer_size);
    return true;
}

bool SDLVulkanRenderer::destroy_window(bool keep_context) {
    RendererContextLock const context_lock(this);
    if (window_created) {
        if (!keep_context) {
            release_resources();
            deinitialize_renderer();
        }
        window_created = false;
    }
    release_swapchain();
    if (renderer_state().window.open) {
        mark_window_closed();
        controller_input.reset();
    }
    destroy_native_window();
    window_fullscreen_mode() = FullscreenMode::windowed;
    return true;
}

void SDLVulkanRenderer::minimize_window() {
    if (auto* const window = native_window(renderer_state().window); window != nullptr) {
        SDL_MinimizeWindow(window);
    }
}

CreatedTimer SDLVulkanRenderer::create_timer(std::int32_t interval_milliseconds, TimerCallback callback) {
    return SDLRenderer::create_timer(interval_milliseconds, callback);
}

void SDLVulkanRenderer::wake_up() {
    SDLRenderer::wake_up();
}

void SDLVulkanRenderer::post_message(RefObject* message) {
    SDLRenderer::post_message(message);
}

void SDLVulkanRenderer::get_cursor_capture(CursorCapture* capture) const {
    SDLRenderer::get_cursor_capture(capture);
}

void SDLVulkanRenderer::set_cursor_position(gui::Point position) {
    SDLRenderer::set_cursor_position(position);
}

IntrusivePointer<gui::SystemCursor> SDLVulkanRenderer::create_system_cursor(gui::SystemCursorType type) {
    return SDLRenderer::create_system_cursor(type);
}

IntrusivePointer<gui::SystemCursor> SDLVulkanRenderer::create_image_cursor(engine::Bitmap const* bitmap, std::int32_t hot_spot_x, std::int32_t hot_spot_y) {
    return SDLRenderer::create_image_cursor(bitmap, hot_spot_x, hot_spot_y);
}

void SDLVulkanRenderer::set_cursor(RefObject* cursor) {
    SDLRenderer::set_cursor(cursor);
}

void SDLVulkanRenderer::show_cursor() {
    SDLRenderer::show_cursor();
}

void SDLVulkanRenderer::hide_cursor() {
    SDLRenderer::hide_cursor();
}

std::int32_t SDLVulkanRenderer::get_cursor_hide_count() const {
    return SDLRenderer::get_cursor_hide_count();
}

BackBufferSize SDLVulkanRenderer::get_back_buffer_size() const {
    return SDLRenderer::get_back_buffer_size();
}

void SDLVulkanRenderer::get_window_rectangle(gui::Rect* rectangle, WindowState* state) const {
    SDLRenderer::get_window_rectangle(rectangle, state);
}

void SDLVulkanRenderer::set_window_state(gui::Rect const* rectangle, WindowState state) {
    SDLRenderer::set_window_state(rectangle, state);
}

void SDLVulkanRenderer::set_title_suffix(char const* suffix) {
    SDLRenderer::set_title_suffix(suffix);
}

bool SDLVulkanRenderer::get_boolean(RendererBoolean type) const {
    if (auto const platform_value = platform_boolean(type); platform_value.has_value()) {
        return *platform_value;
    }
    return VulkanRenderer::get_boolean(type);
}

void SDLVulkanRenderer::set_boolean(RendererBoolean type, bool value) {
    SDLRenderer::set_boolean(type, value);
}

bool SDLVulkanRenderer::process_messages(bool wait) {
    return SDLRenderer::process_messages(wait);
}

void SDLVulkanRenderer::discard_mouse_moved_event() {
    SDLRenderer::discard_mouse_moved_event();
}

void SDLVulkanRenderer::post_close_request() {
    SDLRenderer::post_close_request();
}

std::int32_t SDLVulkanRenderer::run() {
    return SDLRenderer::run();
}

void SDLVulkanRenderer::quit(std::int32_t code) const {
    SDLRenderer::quit(code);
}

void SDLVulkanRenderer::create_controller_input() {
    controller_input = SDLRenderer::create_controller_input();
}

std::uint32_t SDLVulkanRenderer::pixel_color_under_cursor() {
    PackedColor color = {.channels = 0xff000000};
    auto const& window = renderer_state().window;
    auto* const native = native_window(window);
    if (native == nullptr || window.open == 0 || SDL_GetMouseFocus() != native) {
        return color.channels;
    }
    float x = 0;
    float y = 0;
    SDL_GetMouseState(&x, &y);
    auto const scale = window_pixel_scale(window);
    auto const column = static_cast<std::int32_t>(x * scale);
    auto const row = window.back_buffer_size.height - 1 - static_cast<std::int32_t>(y * scale);
    if (column < 0 || row < 0 || column >= window.back_buffer_size.width) {
        return color.channels;
    }
    std::array<std::uint8_t, 4> pixel = {};
    vulkan::VulkanReadColorPixelsCache reader;
    ViewportRectangle const viewport = {.x = column, .y = row, .width = 1, .height = 1};
    RendererContextLock const context_lock(this);
    if (!reader.start_read(context_lock.context, nullptr, 0, &viewport, PixelFormat::rgba8, false)) {
        return color.channels;
    }
    reader.finish_read(nullptr, false, pixel.data());
    color.set_red_fraction(static_cast<float>(pixel[0]) / 255.0f);
    color.set_green_fraction(static_cast<float>(pixel[1]) / 255.0f);
    color.set_blue_fraction(static_cast<float>(pixel[2]) / 255.0f);
    color.set_alpha(0xff);
    return color.channels;
}

void SDLVulkanRenderer::enumerate_display_modes() {
    SDLRenderer::enumerate_display_modes();
}

void SDLVulkanRenderer::paint() {
    if (!window_created) {
        return;
    }
    auto const& hooks = PresentHooks::instance();
    present_frame(hooks.before, hooks.after);
}

}
