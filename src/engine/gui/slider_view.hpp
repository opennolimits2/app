#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {
struct SliderView : View {
    struct SliderKnob;

    SliderView();
    ~SliderView() override;

    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    void set_integer_value(std::int32_t new_value) override;
    void set_numeric_value(double new_value) override;
    bool accepts_focus() override;
    void size_changed(Size const* size) override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    bool navigate(NavigationEvent const* event) override;
    IntrusivePointer<View> clone() override;
    SliderView* as_slider_view() override;

    double minimum = 0.0;
    double maximum = 1.0;
    IntrusivePointer<SliderKnob> knob;
    std::int32_t drag_offset = 0;
    Size knob_size;
    bool dragging = false;
    bool integer_values = false;
    bool vertical = false;

    void set_vertical(bool new_vertical);
    void set_integer_values(bool new_integer_values);
    void set_range(double new_minimum, double new_maximum);
    bool update_knob();
    void step(double fraction);
};
}
