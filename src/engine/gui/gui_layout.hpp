#pragma once

#include "engine/gui/gui_types.hpp"

namespace engine::gui {
struct GuiLayout {
    Size size;
    float scale_x = 0;
    float scale_y = 0;
    float depth = 0;
};
}
