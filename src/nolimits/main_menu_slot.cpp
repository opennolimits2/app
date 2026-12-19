#include "nolimits/main_menu_slot.hpp"

#include "nolimits/interaction_object.hpp"

namespace nolimits {
void MainMenuSlot::reset() {
    object.reset();
    index = -1;
    pressed = false;
    range = {.x = 0.0f, .y = -1.0f};
    texture_index = 0;
    state_code = 0;
}
}
