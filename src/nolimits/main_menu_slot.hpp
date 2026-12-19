#pragma once

#include "engine/gui/gui_initialization.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/main_menu_gestures.hpp"

#include <cstdint>

namespace nolimits {
struct NLInteractionObject;

struct MainMenuSlot {
    engine::IntrusivePointer<NLInteractionObject> object;
    std::int32_t index = -1;
    engine::Vector2<float> range = {.x = 0.0f, .y = -1.0f};
    std::int32_t texture_index = 0;
    bool pressed = false;
    std::int32_t state_code = 0;

    void reset();
};
}
