#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui_timer_callback.hpp"

#include <algorithm>

namespace engine::gui {

void unregister_timer(GuiTimerCallback* timer) {
    auto* const state = GuiState::instance();
    if (state == nullptr) {
        return;
    }
    auto& timers = state->animation_clients;
    auto const removed = std::ranges::find(timers, timer, &IntrusivePointer<GuiTimerCallback>::get);
    if (removed == timers.end()) {
        return;
    }
    timers.erase(removed);
    timers_changed_storage = true;
}

}
