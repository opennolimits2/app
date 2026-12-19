#include "engine/gui/gui_combo_box_view.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {

IntrusivePointer<ComboBoxView> create_combo_box_view() {
    return IntrusivePointer<ComboBoxView>{new ComboBoxView()};
}

void send_release_mouse_capture_event() {
    auto* const state = GuiState::instance();
    if (state == nullptr) {
        return;
    }
    GUIEvent const event(static_cast<std::int32_t>(EventType::release_mouse_capture), nullptr);
    state->process_event(event);
    notify_repaint_listeners();
}
}
