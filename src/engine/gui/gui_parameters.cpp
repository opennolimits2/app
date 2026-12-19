#include "engine/gui/gui_parameters.hpp"

#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_state.hpp"

#include <cstdint>

namespace engine::gui {

void GuiParameters::apply_layout(GuiLayout const* new_layout, Rect const* new_viewport) {
    if (new_viewport->x != viewport.x || new_viewport->y != viewport.y || new_viewport->width != viewport.width ||
        new_viewport->height != viewport.height) {
        viewport = *new_viewport;
    }
    auto* state = GuiState::instance();
    if (state == nullptr) {
        return;
    }
    auto const width = new_layout->size.width;
    auto const height = new_layout->size.height;
    layout.depth = new_layout->depth;
    layout.scale_x = new_layout->scale_x;
    layout.scale_y = new_layout->scale_y;
    auto const resized = width != layout.size.width || height != layout.size.height;
    layout.size = new_layout->size;
    if (!resized) {
        return;
    }
    GUIEvent event(static_cast<std::int32_t>(EventType::screen_changed), nullptr);
    event.payload = EventArguments{.first = width, .second = height};
    state->send_event(event);
}

}
