#include "engine/gui/gui_state.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/renderer.hpp"
#include "nolimits/main.hpp"

#include <cstdint>

namespace engine::gui {

namespace {

constexpr std::uint32_t first_controller_mouse_mode = 2;
constexpr std::uint32_t CONTROLLER_MOUSE_MODE_COUNT = 2;
constexpr std::uint8_t pointer_mouse_mode = 1;
constexpr std::uint8_t loading_mouse_mode = 4;

}

}

namespace nolimits {

std::int8_t set_gui_mouse_mode(std::uint8_t mode) {
    auto& current = engine::gui::mouse_mode_storage;
    auto const previous = current;
    if (previous == mode) {
        return static_cast<std::int8_t>(previous);
    }
    auto* renderer = engine::Renderer::instance();
    if (mode != 0) {
        engine::gui::repaint_request_storage = true;
        if (previous == 0) {
            renderer->hide_cursor();
        }
    } else {
        renderer->show_cursor();
    }
    current = mode;
    return static_cast<std::int8_t>(previous);
}

std::int8_t gui_mouse_mode() {
    return static_cast<std::int8_t>(engine::gui::mouse_mode_storage);
}

bool gui_mouse_captured() {
    auto const mode = engine::gui::mouse_mode_storage;
    if (static_cast<std::uint32_t>(mode) - engine::gui::first_controller_mouse_mode < engine::gui::CONTROLLER_MOUSE_MODE_COUNT) {
        auto* const state = engine::gui::GuiState::instance();
        if (state == nullptr || state->head_mounted == nullptr) {
            return false;
        }
        return state->head_mounted->pending_layout_valid;
    }
    if (mode == engine::gui::pointer_mouse_mode) {
        return engine::Renderer::instance()->get_cursor_hide_count() < 2;
    }
    if (mode == engine::gui::loading_mouse_mode) {
        return false;
    }
    return engine::Renderer::instance()->get_cursor_hide_count() < 1;
}

bool gui_key_event(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action) {
    auto* state = engine::gui::GuiState::instance();
    if (state == nullptr) {
        return false;
    }
    engine::gui::GUIEvent event(static_cast<std::int32_t>(engine::gui::EventType::key), nullptr);
    event.payload = engine::gui::KeyEventPayload{.key = key, .scan_code = scan_code, .action = action};
    return engine::gui::GuiState::instance()->send_event(event);
}

bool gui_character_event(std::uint32_t character) {
    if (engine::gui::character_suppressed_storage) {
        engine::gui::character_suppressed_storage = false;
        return false;
    }
    if (engine::gui::GuiState::instance() == nullptr) {
        return false;
    }
    engine::gui::GUIEvent event(static_cast<std::int32_t>(engine::gui::EventType::character), nullptr);
    event.payload = engine::gui::EventArguments{.first = static_cast<std::int32_t>(character)};
    return engine::gui::GuiState::instance()->send_event(event);
}

void gui_mouse_move_event(engine::gui::Point const* position) {
    if (engine::gui::GuiState::instance() == nullptr) {
        return;
    }
    engine::gui::GuiLayout hit;
    if (!engine::gui::GuiState::instance()->pointer_hit_for_screen( position->x, position->y, &hit)) {
        return;
    }
    if (engine::gui::GuiState::instance()->head_mounted != nullptr) {
        return;
    }
    engine::gui::GuiState::instance()->apply_layout(&hit);
}

bool gui_mouse_click(std::int32_t button, std::int32_t action, engine::gui::Point const* position) {
    if (engine::gui::GuiState::instance() == nullptr) {
        return false;
    }
    engine::gui::GuiLayout hit;
    if (!engine::gui::GuiState::instance()->pointer_hit_for_screen( position->x, position->y, &hit)) {
        return false;
    }
    return engine::gui::GuiState::instance()->send_pointer_button_event( static_cast<engine::MouseButton>(button), static_cast<engine::gui::ButtonAction>(action), &hit);
}

}
