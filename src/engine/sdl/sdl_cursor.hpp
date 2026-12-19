#pragma once

#include "engine/gui/system_cursor.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::sdl {
struct SDLCursor : gui::SystemCursor {
    SDLCursor(gui::SystemCursorType cursor_shape, void* cursor, bool is_drawn_by_gui);
    ~SDLCursor() override;

    void* native_cursor = nullptr;
    bool drawn_by_gui = false;
};
}
