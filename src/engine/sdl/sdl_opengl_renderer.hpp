#pragma once

#include "engine/opengl/opengl_renderer.hpp"
#include "engine/sdl/sdl_opengl_renderer_context.hpp"
#include "engine/sdl/sdl_opengl_window.hpp"
#include "engine/sdl/sdl_renderer.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace engine::sdl {
struct SDLOpenGLRenderer : opengl::OpenGLRenderer, SDLRenderer {
    SDLOpenGLRenderer();
    RendererContext* get_context(bool* needs_lock) const override;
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
    void get_vector(RendererVector type, float* value) const override;
    void get_integer(RendererInteger type, std::int32_t* value) const override;
    bool get_boolean(RendererBoolean type) const override;
    void set_boolean(RendererBoolean type, bool value) override;
    void get_name(RendererName type, std::string* name) const override;
    bool process_messages(bool wait) override;
    void discard_mouse_moved_event() override;
    void post_close_request() override;
    std::int32_t run() override;
    void quit(std::int32_t code) const override;
    void create_controller_input() override;
    std::uint32_t pixel_color_under_cursor() override;
    void enumerate_display_modes() override;
    std::uint32_t gpu_processing_flags() const override;
    void paint() override;

    void destroy_device_objects();
    void swap_window_buffers();

    mutable SDLOpenGLRendererContext context;
    SDLOpenGLWindow opengl_window;
    std::vector<std::int32_t> multisample_modes;
    bool context_needs_locking = false;
    bool vertical_sync = false;

private:
    static opengl::OpenGLRendererClass renderer_class_of_context_version(std::int32_t major_version, std::int32_t minor_version);
    static void set_context_attributes(std::int32_t alpha_size, std::int32_t depth_size, std::int32_t stencil_size, bool core_profile);
};
}
