#pragma once

#include "engine/cursor_capture.hpp"
#include "engine/sdl/native_window.hpp"
#include "engine/spin_lock.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace engine::sdl {

struct SDLRendererState {
    SpinLock lock;
    bool document_edited = false;
    bool window_created_before = false;
    bool window_drag_active = false;
    bool report_mouse_outside_window = false;
    bool restore_relative_mouse = false;
    bool cursor_hidden = false;
    bool relative_mouse_mode = false;
    bool cursor_warped = false;
    bool window_closed = false;
    bool invisible_cursor_active = false;
    bool filter_mouse_motion = false;
    bool text_command_received = false;
    std::int32_t cursor_hide_count = 0;
    std::int32_t exit_code = 0;
    std::int32_t event_nesting = 0;
    std::uint32_t power_assertion = 0;
    std::uint64_t message_depth = 0;
    void* invisible_cursor = nullptr;
    void* text_input_helper = nullptr;
    CursorCapture cursor_capture;
    std::vector<std::uint32_t> timer_identifiers;
    std::string window_title;
    std::string title_suffix;
    NativeWindow window;
};

SDLRendererState& renderer_state();
inline bool application_active = false;
inline bool application_hidden = false;
bool& quit_requested();
inline bool renderer_ready = false;

}
