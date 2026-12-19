#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/key_code.hpp"
#include "engine/sdl/mouse_location.hpp"

#include <cstdint>

namespace engine::sdl {

void process_event(void* event);
void locate_mouse_event(MouseLocation* location, void* event, gui::Point* delta);
void process_key_code(KeyCode key, std::int32_t scan_code, bool pressed);

}
