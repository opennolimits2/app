#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {
struct ColorFieldView : View {
    ColorFieldView();

    bool handle_object_event(ObjectEventData const* data) override;
    char const* skin_class_name() const override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    bool mouse_double_click(MouseButton button, Point const* point) override;
    IntrusivePointer<View> clone() override;
    ColorFieldView* as_color_field_view() override;
    void set_foreground_color(std::uint32_t color) override;

    bool picks_color = true;
    bool shows_tooltip_from_color = false;

    void set_shows_tooltip_from_color(bool shows);
    void update_tooltip_from_color();
};
}
