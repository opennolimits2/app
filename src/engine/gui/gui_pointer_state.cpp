#include "engine/gui/gui_pointer_state.hpp"

#include "engine/gui/gui_event.hpp"

namespace engine::gui {
Point GuiPointerState::current_position() {
    GuiPointerState state;
    state.read();
    return state.position;
}
}
