#include "engine/gui/spin_button_view.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/text_field_view.hpp"

#include <cstdint>

namespace engine::gui {
char const* SpinButtonView::UpButton::skin_class_name() const {
    return "spinButtonUp";
}

char const* SpinButtonView::DownButton::skin_class_name() const {
    return "spinButtonDown";
}

namespace {
template <typename Element>
void install_spin_element(IntrusivePointer<Element>& slot) {
    auto* element = new Element();
    element->apply_current_skin();
    slot.reset(element);
}
}

SpinButtonView::SpinButtonView() {
    install_spin_element(up_button);
    install_spin_element(down_button);
    add_element(up_button.get());
    add_element(down_button.get());
    apply_current_skin();
}

SpinButtonView::~SpinButtonView() = default;

void SpinButtonView::set_buddy_identifier(char const* new_identifier) {
    buddy_identifier.assign(new_identifier);
}

void SpinButtonView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    auto const height = default_size.height;
    auto const width = default_size.width;
    auto& up = up_button->rect;
    up.x = 0;
    up.y = 0;
    up.width = width;
    auto const half = height / 2;
    up.height = half;
    auto& down = down_button->rect;
    down.x = 0;
    down.y = half;
    down.width = width;
    down.height = half;
    set_preferred_size(width, height);
}

void SpinButtonView::step_buddy(bool up) {
    if (!is_enabled()) {
        explain_disabled();
        return;
    }
    auto const direction = up ? 1 : -1;
    fire_simple_event(ViewEvent::spin_stepped, direction);
    if (buddy_identifier.empty() || window == nullptr) {
        return;
    }
    auto const buddy = window->find_view(buddy_identifier.c_str());
    if (buddy.get() == nullptr) {
        return;
    }
    auto* const text_field = buddy->as_text_field_view();
    if (text_field != nullptr && text_field->value_type != TextFieldValueType::integer) {
        if (text_field->value_type == TextFieldValueType::number) {
            buddy->set_numeric_value(buddy->numeric_value() + static_cast<double>(direction));
        }
        return;
    }
    buddy->set_integer_value(buddy->integer_value() + direction);
}

bool SpinButtonView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const*) {
    if (button != MouseButton::left) {
        return true;
    }
    if (down) {
        if (!up_pressed && down_button->rect.contains(*point)) {
            down_button->pressed = true;
            down_pressed = true;
            invalidate_area(nullptr);
            return true;
        }
        if (!down_pressed && up_button->rect.contains(*point)) {
            up_button->pressed = true;
            up_pressed = true;
            invalidate_area(nullptr);
        }
        return true;
    }
    if (up_pressed) {
        up_pressed = false;
        up_button->pressed = false;
        step_buddy(true);
        invalidate_area(nullptr);
        return true;
    }
    if (!down_pressed) {
        return true;
    }
    down_pressed = false;
    down_button->pressed = false;
    step_buddy(false);
    invalidate_area(nullptr);
    return true;
}

bool SpinButtonView::mouse_moved(Point const* point) {
    View::mouse_moved(point);
    auto const inside_up = up_button->rect.contains(*point);
    auto const inside_down = down_button->rect.contains(*point);
    if (up_pressed) {
        if (up_button->pressed != inside_up) {
            up_button->pressed = inside_up;
            invalidate_area(nullptr);
        }
        return true;
    }
    if (!down_pressed) {
        return true;
    }
    if (down_button->pressed != inside_down) {
        down_button->pressed = inside_down;
        invalidate_area(nullptr);
    }
    return true;
}

char const* SpinButtonView::skin_class_name() const {
    return "spinButtonView";
}

SpinButtonView* SpinButtonView::as_spin_button_view() {
    return this;
}
}
