#include "engine/sdl/sdl_cursor.hpp"

#include "engine/sdl/sdl_native.hpp"

namespace engine::sdl {

SDLCursor::SDLCursor(gui::SystemCursorType cursor_shape, void* cursor, bool is_drawn_by_gui) : native_cursor(cursor), drawn_by_gui(is_drawn_by_gui) {
    shape = cursor_shape;
}

SDLCursor::~SDLCursor() {
    if (native_cursor != nullptr) {
        SDL_DestroyCursor(static_cast<SDL_Cursor*>(native_cursor));
    }
}

}
