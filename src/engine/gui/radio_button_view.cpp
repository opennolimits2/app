#include "engine/gui/radio_button_view.hpp"

#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/radio_button_group_view.hpp"

#include <cstdint>

namespace engine::gui {
RadioButtonView::RadioButtonView() {
    apply_current_skin();
}

RadioButtonView::~RadioButtonView() = default;

IntrusivePointer<View> RadioButtonView::clone() {
    auto* const created = new RadioButtonView();
    copy_properties(created);
    return IntrusivePointer<View>{created};
}

void RadioButtonView::set_boolean_value(bool new_value) {
    if (new_value && parent_view != nullptr) {
        auto* const group = parent_view->as_radio_button_group_view();
        if (group != nullptr) {
            group->select_button(this);
        }
    }
    View::set_boolean_value(new_value);
}

bool RadioButtonView::is_in_state(std::int32_t state) const {
    if (state == static_cast<std::int32_t>(State::pressed)) {
        return pressed;
    }
    return View::is_in_state(state);
}

void RadioButtonView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    style->find_size("buttonSize", &button_size, true);
    style->find_point("textOffset", &text_offset, true);
    font = style->find_font("font");
    update_size();
}

void RadioButtonView::set_rect(Rect const* requested) {
    place_at_preferred_size(requested);
}

void RadioButtonView::text_changed() {
    update_size();
}

bool RadioButtonView::mouse_button(MouseButton button, bool down, Point const*, KeyModifier const*) {
    if (button != MouseButton::left) {
        return true;
    }
    if (down) {
        if (!is_enabled()) {
            explain_disabled();
            return true;
        }
        if (pressed) {
            return true;
        }
        pressed = true;
        tracking = true;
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
    if (!this->boolean_value()) {
        this->set_boolean_value(true);
        press(true);
    }
    pressed = false;
    invalidate_area(nullptr);
    return true;
}

char const* RadioButtonView::skin_class_name() const {
    return "radioButtonView";
}

RadioButtonView* RadioButtonView::as_radio_button_view() {
    return this;
}

bool RadioButtonView::highlights_on_hover() const {
    return !pressed;
}
}
