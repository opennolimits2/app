#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/sdl/mouse_location.hpp"

#include <cstdint>

namespace engine::sdl {

void process_event(void* event);
void locate_mouse_event(MouseLocation* location, void* event, gui::Point* delta);
void process_key_code(std::uint16_t key_code, bool pressed);

}
