#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui.hpp"

#include "engine/gui/gui_initialization.hpp"
#include "engine/renderer.hpp"

#include <cstddef>
#include <cstdint>

namespace engine::gui {

namespace {

constexpr std::uint8_t first_pointer_mode = 1;
constexpr std::uint8_t second_pointer_mode = 2;

}

bool head_mounted_pointer(Vector3<float>* hit_point, Vector3<float>* origin) {
    auto* const state = GuiState::instance();
    if (state == nullptr) {
        return false;
    }
    auto const mode = mouse_mode_storage;
    auto* head_mounted = state->head_mounted.get();
    if (static_cast<std::uint8_t>(mode - second_pointer_mode) >= 2) {
        if (mode != first_pointer_mode) {
            return false;
        }
        auto* const renderer = Renderer::instance();
        if (renderer->get_cursor_hide_count() > 1) {
            return false;
        }
        if (!renderer->get_boolean(RendererBoolean::application_active)) {
            return false;
        }
        head_mounted = GuiState::instance()->head_mounted.get();
    }
    if (head_mounted == nullptr) {
        return false;
    }
    if (!head_mounted->pending_layout_valid) {
        return false;
    }
    if (head_mounted->active != HeadMountedPointerMode::controller) {
        return false;
    }
    *hit_point = head_mounted->pointer_hit_point;
    *origin = head_mounted->pointer_origin;
    return true;
}

}
