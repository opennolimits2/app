#pragma once

#include "engine/renderer_probe.hpp"
#include "engine/sdl/sdl_renderer.hpp"
#include "engine/vulkan/vulkan_renderer.hpp"

#include <cstdint>

namespace engine::sdl {

struct SDLVulkanRenderer : vulkan::VulkanRenderer, SDLRenderer {
    static RendererProbe probe();

    SDLVulkanRenderer();

    DisplayMode get_desktop_display_mode() const override;
    DisplayMode get_current_display_mode() const override;
    bool init(RendererFeatures const* features, VirtualRealityDevice* display) override;
    void deinit() override;
    bool create_window(char const* title, WindowMode mode, std::uint32_t const* flags, std::int64_t, bool, gui::Rect const* rectangle,
                       std::uint8_t multisample_quality) override;
    bool destroy_window(bool keep_context) override;
    void minimize_window() override;
    CreatedTimer create_timer(std::int32_t interval_milliseconds, TimerCallback callback) override;
    void wake_up() override;
    void post_message(RefObject* message) override;
    void get_cursor_capture(CursorCapture* capture) const override;
    void set_cursor_position(gui::Point position) override;
    IntrusivePointer<gui::SystemCursor> create_system_cursor(gui::SystemCursorType type) override;
    IntrusivePointer<gui::SystemCursor> create_image_cursor(engine::Bitmap const* bitmap, std::int32_t hot_spot_x, std::int32_t hot_spot_y) override;
    void set_cursor(RefObject* cursor) override;
    void show_cursor() override;
    void hide_cursor() override;
    std::int32_t get_cursor_hide_count() const override;
    BackBufferSize get_back_buffer_size() const override;
    void get_window_rectangle(gui::Rect* rectangle, WindowState* state) const override;
    void set_window_state(gui::Rect const* rectangle, WindowState state) override;
    void set_title_suffix(char const* suffix) override;
    bool get_boolean(RendererBoolean type) const override;
    void set_boolean(RendererBoolean type, bool value) override;
    bool process_messages(bool wait) override;
    void discard_mouse_moved_event() override;
    void post_close_request() override;
    std::int32_t run() override;
    void quit(std::int32_t code) const override;
    void create_controller_input() override;
    std::uint32_t pixel_color_under_cursor() override;
    void enumerate_display_modes() override;
    void paint() override;
};

}
