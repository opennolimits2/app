#pragma once

#include "engine/back_buffer_size.hpp"
#include "engine/fullscreen_mode.hpp"
#include "engine/gui/gui_types.hpp"

#include <cstdint>

namespace engine::sdl {

struct NativeWindow {
    std::uint32_t display = 0;
    void* window = nullptr;
    void* window_delegate = nullptr;
    gui::Point saved_cursor_position;
    BackBufferSize back_buffer_size;
    FullscreenMode fullscreen_mode = FullscreenMode::windowed;
    bool display_captured = false;
    bool open = false;
};

}
