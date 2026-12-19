#include "nolimits/play.hpp"

#include "nolimits/main.hpp"

#include <cstdint>

namespace nolimits {
PlayInputScope::~PlayInputScope() {
    if (mouse_mode_replaced) {
        set_gui_mouse_mode(static_cast<std::uint8_t>(saved_mouse_mode));
    }
    play->cursor_shown = saved_cursor_shown;
    play->input_enabled = saved_input_enabled;
    play->input_scope_active = saved_input_scope_active;
    if (auto* const top = play->active_scope; top != nullptr) {
        play->active_scope = top->next;
        top->next = nullptr;
    }
}
}
