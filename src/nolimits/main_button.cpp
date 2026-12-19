#include "nolimits/main_button.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/image_map_view.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/renderer.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_intern.hpp"

#include <cstddef>
#include <cstdint>
#include <list>
#include <new>
#include <string>

namespace nolimits {

namespace {

enum class ButtonImage {
    normal,
    highlighted,
    pressed,
};

}

bool MainButton::opaque_at(engine::gui::Point const* point) const {
    std::uint32_t color = 0;
    auto const inside = pixel_at(point, &color);
    return inside && static_cast<std::int32_t>(color) < 0;
}

engine::gui::Point MainButton::visible_screen_end() const {
    auto const area = visible_screen_rect();
    return {
        .x = static_cast<std::int32_t>(static_cast<float>(area.width) * 0.9f + static_cast<float>(area.x)),
        .y = static_cast<std::int32_t>(static_cast<float>(area.height) * 0.9f + static_cast<float>(area.y)),
    };
}

void MainButton::mouse_entered() {
    engine::gui::View::mouse_entered();
    if (pressed) {
        return;
    }
    this->set_integer_value(static_cast<std::int32_t>(ButtonImage::highlighted));
}

void MainButton::mouse_exited() {
    engine::gui::View::mouse_exited();
    if (pressed) {
        return;
    }
    this->set_integer_value(static_cast<std::int32_t>(ButtonImage::normal));
}

bool MainButton::mouse_moved(engine::gui::Point const* point) {
    auto const hit = opaque_at(point);
    if (!pressed) {
        return hit;
    }
    this->set_integer_value(static_cast<std::int32_t>(hit ? ButtonImage::pressed : ButtonImage::normal));
    return true;
}

bool MainButton::mouse_button(engine::MouseButton button, bool down, engine::gui::Point const* point, engine::KeyModifier const*) {
    if (button != engine::MouseButton::left) {
        return false;
    }
    std::uint32_t color = 0;
    if (!pixel_at(point, &color)) {
        if (down || !pressed) {
            return false;
        }
        pressed = false;
        return true;
    }
    auto const opaque = static_cast<std::int32_t>(color) < 0;
    if (down) {
        if (!opaque) {
            return false;
        }
        set_focused(true);
        pressed = true;
        this->set_integer_value(static_cast<std::int32_t>(ButtonImage::pressed));
        return true;
    }
    if (!pressed) {
        return false;
    }
    pressed = false;
    if (!opaque) {
        return true;
    }
    this->set_integer_value(static_cast<std::int32_t>(ButtonImage::highlighted));
    press(true);
    return true;
}

bool MainButton::key_down(engine::KeyCode key, std::int32_t, engine::KeyAction action) {
    if (action != engine::KeyAction::pressed) {
        return false;
    }
    auto& view = *this;
    auto const shown = view.integer_value();
    if (static_cast<std::uint32_t>(shown - 1) > 1) {
        return false;
    }
    if (key != engine::KeyCode::enter && key != engine::KeyCode::return_key && key != engine::KeyCode::space) {
        return false;
    }
    engine::gui::suppress_next_character();
    view.press(true);
    return true;
}

bool MainButton::navigate(engine::gui::NavigationEvent const* event) {
    auto& view = *this;
    auto const shown = view.integer_value();
    if (static_cast<std::uint32_t>(shown - 1) > 1) {
        return false;
    }
    switch (event->command) {
    case engine::gui::NavigationCommand::previous:
        if (!view.has_focus()) {
            return false;
        }
        if (event->pressed == engine::gui::NavigationPressState::pressed) {
            engine::gui::GuiState::instance()->focus_previous_view(view.window, true);
        }
        return true;
    case engine::gui::NavigationCommand::next:
        if (!view.has_focus()) {
            return false;
        }
        if (event->pressed == engine::gui::NavigationPressState::pressed) {
            engine::gui::GuiState::instance()->focus_next_view(view.window, true);
        }
        return true;
    case engine::gui::NavigationCommand::select:
        if (event->pressed == engine::gui::NavigationPressState::pressed) {
            view.press(true);
        }
        return true;
    default:
        return false;
    }
}

void MainButton::focus_lost(engine::gui::FocusReason) {
    this->set_integer_value(static_cast<std::int32_t>(ButtonImage::normal));
}

void MainButton::focus_gained(engine::gui::FocusReason) {
    this->set_integer_value(static_cast<std::int32_t>(ButtonImage::highlighted));
}

bool MainButton::accepts_focus() {
    return true;
}

MainButton::MainButton() {
    set_opaque(true);
    set_fix_alpha(true);
    flags |= static_cast<std::uint32_t>(engine::gui::ViewFlag::focusable);
}

void MainButton::load_images(engine::JobState& job, engine::FilePath const& normal, engine::FilePath const& hover, engine::FilePath const& pressed_image_path) {
    auto const has_normal = !normal.text.empty();
    auto const has_hover = !hover.text.empty();
    auto const has_pressed = !pressed_image_path.text.empty();
    reserve_images(static_cast<std::size_t>(has_normal) + static_cast<std::size_t>(has_hover) + static_cast<std::size_t>(has_pressed));
    if (has_normal) {
        load_image(job, normal, 0);
    }
    if (has_hover) {
        load_image(job, hover, 1);
    }
    if (has_pressed) {
        load_image(job, pressed_image_path, 2);
    }
}

bool MainButton::mouse_cursor(engine::gui::Point const* point, engine::IntrusivePointer<engine::gui::SystemCursor>* cursor) {
    std::uint32_t color = 0;
    auto const inside = pixel_at(point, &color);
    if (!inside || static_cast<std::int32_t>(color) >= 0) {
        return false;
    }
    cursor->reset(engine::gui::SystemCursor::for_type(engine::gui::SystemCursorType::pointing_hand).release_ownership());
    return true;
}
}
