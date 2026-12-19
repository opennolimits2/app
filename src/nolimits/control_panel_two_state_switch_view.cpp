#include "nolimits/control_panel_two_state_switch_view.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui.hpp"
#include "nolimits/control_panel_view.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace nolimits {
ControlPanelTwoStateSwitchView::ControlPanelTwoStateSwitchView(engine::JobState* job, engine::RefObject* event_callback, std::string const& identifier,
                                                                   engine::gui::BitmapLoader* bitmap_loader) {
    set_fix_alpha(true);
    set_event_callback_object(event_callback);
    set_identifier_string(identifier);
    set_bitmap_loader(bitmap_loader);
    set_hand_cursor(true);
    reserve_images(2);
    flags = flags & ~static_cast<std::uint32_t>(engine::gui::ViewFlag::focusable);
    {
        engine::FilePath const path("base:data/coaster/controlpanel/rendered/switch1_315deg.png");
        load_image(*job, path, 0);
    }
    {
        engine::FilePath const path("base:data/coaster/controlpanel/rendered/switch1_45deg.png");
        load_image(*job, path, 1);
    }
}

void ControlPanelTwoStateSwitchView::set_boolean_value(bool value) {
    engine::gui::View::set_boolean_value(value);
    engine::gui::ImageMapView::set_integer_value(value);
}

void ControlPanelTwoStateSwitchView::set_integer_value(std::int32_t value) {
    set_boolean_value(value != 0);
}

bool ControlPanelTwoStateSwitchView::accepts_focus() {
    return is_enabled();
}

void ControlPanelTwoStateSwitchView::paint(engine::gui::Graphics* graphics) {
    paint_focus_frame(*this, graphics);
}

bool ControlPanelTwoStateSwitchView::mouse_button(engine::MouseButton button, bool down, engine::gui::Point const* point, engine::KeyModifier const*) {
    if (button != engine::MouseButton::left || !down) {
        return false;
    }
    std::uint32_t color = 0;
    if (!pixel_at(point, &color)) {
        return false;
    }
    if (static_cast<std::int32_t>(color) >= 0) {
        return false;
    }
    auto* const gui_object = this;
    if (gui_object->is_enabled()) {
        gui_object->set_boolean_value(!gui_object->boolean_value());
    } else {
        explain_disabled();
    }
    return true;
}

bool ControlPanelTwoStateSwitchView::key_down(engine::KeyCode key, std::int32_t, engine::KeyAction action) {
    auto* const gui_object = this;
    if (!gui_object->is_enabled()) {
        return false;
    }
    if (key == engine::KeyCode::space) {
        if (action != engine::KeyAction::released) {
            gui_object->set_boolean_value(!gui_object->boolean_value());
        }
        return true;
    }
    if (key == engine::KeyCode::down || key == engine::KeyCode::left) {
        if (action != engine::KeyAction::released) {
            gui_object->set_boolean_value(false);
        }
        return true;
    }
    if (key == engine::KeyCode::up || key == engine::KeyCode::right) {
        if (action != engine::KeyAction::released) {
            gui_object->set_boolean_value(true);
        }
        return true;
    }
    return false;
}

bool ControlPanelTwoStateSwitchView::navigate(engine::gui::NavigationEvent const* event) {
    auto* const gui_object = this;
    using engine::gui::NavigationCommand;
    if (event->command == NavigationCommand::down) {
        if (event->pressed != engine::gui::NavigationPressState::released) {
            gui_object->set_boolean_value(false);
        }
        return true;
    }
    if (event->command == NavigationCommand::up) {
        if (event->pressed != engine::gui::NavigationPressState::released) {
            gui_object->set_boolean_value(true);
        }
        return true;
    }
    if (event->command == NavigationCommand::select) {
        if (event->pressed != engine::gui::NavigationPressState::released) {
            gui_object->set_boolean_value(!gui_object->boolean_value());
        }
        return true;
    }
    return false;
}
}
