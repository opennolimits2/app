#pragma once

#include "engine/gui/gui_batches.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/scalar_math.hpp"

#include <cstdint>

namespace engine::gui {
struct GuiPointerState {
    Point position;
    float depth = 0.0f;
    bool primary_pressed = false;
    bool tertiary_pressed = false;
    bool secondary_pressed = false;

    void read();
    static Point current_position();
};
}
