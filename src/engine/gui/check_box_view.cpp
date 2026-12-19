#include "engine/gui/check_box_view.hpp"

#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_skin.hpp"

#include <cstdint>

namespace engine::gui {
CheckBoxView::CheckBoxView() {
    flags |= static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
}

CheckBoxView::~CheckBoxView() = default;

IntrusivePointer<View> CheckBoxView::clone() {
    auto* const created = new CheckBoxView();
    copy_properties(created);
    return IntrusivePointer<View>{created};
}

bool CheckBoxView::accepts_focus() {
    return is_enabled();
}

void CheckBoxView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    style->find_size("buttonSize", &button_size, true);
    style->find_point("textOffset", &text_offset, true);
    font = style->find_font("font");
    update_size();
}

void CheckBoxView::text_changed() {
    update_size();
}

void CheckBoxView::set_rect(Rect const* requested) {
    place_at_preferred_size(requested);
}

bool CheckBoxView::is_in_state(std::int32_t state) const {
    if (state == static_cast<std::int32_t>(State::pressed)) {
        return pressed;
    }
    return View::is_in_state(state);
}

void CheckBoxView::toggle() {
    pressed = false;
    tracking = false;
    this->set_boolean_value(!this->boolean_value());
    press(true);
}

bool CheckBoxView::mouse_button(MouseButton button, bool down, Point const*, KeyModifier const*) {
    if (button != MouseButton::left) {
        return true;
    }
    if (down) {
        if (!is_enabled()) {
            explain_disabled();
            return true;
        }
        pressed = true;
        tracking = true;
        focus_on_click();
        invalidate_area(nullptr);
        return true;
    }
    if (!tracking) {
        return true;
    }
    tracking = false;
    if (!pressed) {
        return true;
    }
    toggle();
    return true;
}

bool CheckBoxView::key_down(KeyCode key, std::int32_t, KeyAction action) {
    if (!has_focus()) {
        return false;
    }
    auto const enabled = is_enabled();
    if (key != KeyCode::space || !enabled) {
        return false;
    }
    if (action != KeyAction::pressed) {
        return true;
    }
    toggle();
    return true;
}

bool CheckBoxView::navigate(NavigationEvent const* event) {
    if (!has_focus()) {
        return false;
    }
    auto const enabled = is_enabled();
    if (!enabled || event->command != NavigationCommand::select) {
        return false;
    }
    if (event->pressed != NavigationPressState::pressed) {
        return true;
    }
    toggle();
    return true;
}

bool CheckBoxView::press_if_enabled() {
    auto const enabled = is_enabled();
    if (enabled) {
        toggle();
    }
    return enabled;
}

char const* CheckBoxView::skin_class_name() const {
    return "checkboxView";
}

CheckBoxView* CheckBoxView::as_check_box_view() {
    return this;
}

bool CheckBoxView::highlights_on_hover() const {
    return !pressed;
}
}
