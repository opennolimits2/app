#pragma once

#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"

#include <cstdint>

namespace engine::gui {
struct RadioButtonView;

struct RadioButtonGroupView : View {
    RadioButtonGroupView();

    void set_enabled(bool enabled) override;
    char const* skin_class_name() const override;
    void set_integer_value(std::int32_t new_value) override;
    RadioButtonGroupView* as_radio_button_group_view() override;

    bool updates_buttons = true;

    void select_button(RadioButtonView* button);
};
}
