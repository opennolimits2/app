#include "engine/gui/radio_button_group_view.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/radio_button_view.hpp"

#include <cstdint>

namespace engine::gui {
RadioButtonGroupView::RadioButtonGroupView() {
    value = -1.0;
    apply_current_skin();
}

void RadioButtonGroupView::set_integer_value(std::int32_t new_value) {
    View::set_integer_value(new_value);
    if (!updates_buttons) {
        return;
    }
    auto const count = static_cast<std::int32_t>(child_views.size());
    auto radio_index = 0;
    for (auto index = 0; index < count; ++index) {
        auto const child = child_view_at(index);
        auto* const radio = child->as_radio_button_view();
        if (radio == nullptr) {
            continue;
        }
        radio->set_boolean_value(radio_index == new_value);
        ++radio_index;
    }
}

void RadioButtonGroupView::set_enabled(bool enabled) {
    View::set_enabled(enabled);
    auto const count = static_cast<std::int32_t>(child_views.size());
    for (auto index = 0; index < count; ++index) {
        auto const child = child_view_at(index);
        auto* const radio = child->as_radio_button_view();
        if (radio != nullptr) {
            radio->set_enabled(enabled);
        }
    }
}

void RadioButtonGroupView::select_button(RadioButtonView* button) {
    if (!updates_buttons) {
        return;
    }
    updates_buttons = false;
    auto const count = static_cast<std::int32_t>(child_views.size());
    auto selected = 0;
    if (count >= 1) {
        auto radio_index = 0;
        for (auto index = 0; index < count; ++index) {
            auto const child = child_view_at(index);
            auto* const radio = child->as_radio_button_view();
            if (radio == nullptr) {
                continue;
            }
            if (radio == button) {
                selected = radio_index;
            }
            ++radio_index;
        }
        radio_index = 0;
        for (auto index = 0; index < count; ++index) {
            auto const child = child_view_at(index);
            auto* const radio = child->as_radio_button_view();
            if (radio == nullptr) {
                continue;
            }
            if (radio_index != selected) {
                radio->set_boolean_value(false);
            }
            ++radio_index;
        }
    }
    this->set_integer_value(selected);
    updates_buttons = true;
}

char const* RadioButtonGroupView::skin_class_name() const {
    return "radioButtonGroup";
}

RadioButtonGroupView* RadioButtonGroupView::as_radio_button_group_view() {
    return this;
}
}
