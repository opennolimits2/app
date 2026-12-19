#pragma once

#include "engine/gui/gui_initialization.hpp"
#include "nolimits/main_menu_gestures.hpp"

namespace nolimits {
struct MainMenuContent;

struct MainMenuPointerState {
    MainMenuGestures gestures;
    engine::gui::MouseState mouse;

    void update(engine::StereoViewSetup const* setup, MainMenuContent* content);
};
}
