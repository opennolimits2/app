#include "engine/gui/gui_initialization.hpp"

#include "engine/gui/gui_state.hpp"
#include "engine/ref_object.hpp"

#include <algorithm>
#include <utility>

namespace engine::gui {

void register_repaint_listener(RefObject* listener) {
    auto* const state = GuiState::instance();
    if (state == nullptr) {
        return;
    }
    state->repaint_listeners.push_back(IntrusivePointer<RefObject>::retained(listener));
    repaint_listeners_stopped = true;
}

void unregister_repaint_listener(RefObject* listener) {
    auto* const state = GuiState::instance();
    if (state == nullptr) {
        return;
    }
    auto& listeners = state->repaint_listeners;
    auto const position = std::ranges::find(listeners, listener, &IntrusivePointer<RefObject>::get);
    if (position == listeners.end()) {
        return;
    }
    listeners.erase(position);
    repaint_listeners_stopped = true;
}

}
