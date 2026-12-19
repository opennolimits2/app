#pragma once

#include "engine/back_buffer_size.hpp"
#include "engine/created_timer.hpp"
#include "engine/cursor_capture.hpp"
#include "engine/display_mode.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/timer.hpp"
#include "engine/window_mode.hpp"
#include "engine/window_state.hpp"

#include <cstdint>
#include <memory>
#include <optional>

namespace engine {
struct AbstractInput;
struct Bitmap;
struct RefObject;
enum class RendererBoolean : std::uint32_t;
}

namespace engine::sdl {
struct SDLRenderer {
    static SDLRenderer*& instance();

    SDLRenderer();
    virtual ~SDLRenderer();
    virtual void paint() = 0;
    virtual void on_activation_changed(bool active);

    DisplayMode get_desktop_display_mode() const;
    DisplayMode get_current_display_mode() const;
    CreatedTimer create_timer(std::int32_t interval_milliseconds, TimerCallback callback);
    void wake_up();
    void post_message(RefObject* message);
    void get_cursor_capture(CursorCapture* capture) const;
    void set_cursor_position(gui::Point position);
    IntrusivePointer<gui::SystemCursor> create_system_cursor(gui::SystemCursorType type);
    IntrusivePointer<gui::SystemCursor> create_image_cursor(Bitmap const* bitmap, std::int32_t hot_spot_x, std::int32_t hot_spot_y);
    void set_cursor(RefObject* cursor);
    void show_cursor();
    void hide_cursor();
    std::int32_t get_cursor_hide_count() const;
    BackBufferSize get_back_buffer_size() const;
    void get_window_rectangle(gui::Rect* rectangle, WindowState* state) const;
    void set_window_state(gui::Rect const* rectangle, WindowState state);
    void set_title_suffix(char const* suffix);
    std::optional<bool> platform_boolean(RendererBoolean type) const;
    void set_boolean(RendererBoolean type, bool value);
    bool process_messages(bool wait);
    void discard_mouse_moved_event();
    void post_close_request();
    std::int32_t run();
    void quit(std::int32_t code) const;
    std::unique_ptr<AbstractInput> create_controller_input();
    void enumerate_display_modes();
    void refresh_display();
    void render_pending_frame();

protected:
    void initialize_platform();
    void deinitialize_platform();
    void reset_window_state(char const* title);
    bool create_native_window(char const* title, WindowMode mode, std::uint32_t flags, gui::Rect const* rectangle, std::uint64_t graphics_window_flags);
    void initialize_native_window();
    void mark_window_open();
    void mark_window_closed();
    void destroy_native_window();

    DisplayMode desktop_display_mode;
    DisplayMode current_display_mode;

private:
    void render_if_visible();
    void update_window_title();
    void center_cursor();
    static bool compute_desktop_display_mode(DisplayMode* mode, float* scale);
};
}
