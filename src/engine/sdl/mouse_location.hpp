#pragma once

#include "engine/gui/gui_types.hpp"

#include <cstdint>

namespace engine::sdl {

struct MouseLocation {
    gui::Point position;
    bool for_main_window = false;
    bool inside_view = false;
};

}
