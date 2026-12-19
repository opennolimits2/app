#pragma once

#include "engine/gui/gui_types.hpp"

#include <cstdint>

namespace engine {

struct CursorCapture {
    gui::Point position;
    bool primary_pressed = false;
    bool secondary_pressed = false;
    bool tertiary_pressed = false;
};

}
