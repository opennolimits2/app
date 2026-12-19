#pragma once

#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/image_map_view.hpp"

#include <cstdint>
#include <string>

namespace engine {
struct JobState;
}

namespace nolimits {
enum class ControlPanelButtonStyle {
    button1,
    button2,
    button3,
    button4,
};

enum class ControlPanelColor {
    red,
    green,
    blue,
    orange,
};

void paint_focus_frame(engine::gui::ImageMapView& image_map_view, engine::gui::Graphics* graphics);

}
