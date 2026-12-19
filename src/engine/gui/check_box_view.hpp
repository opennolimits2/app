#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {
struct CheckBoxView : View {
    CheckBoxView();
    ~CheckBoxView() override;

    bool press_if_enabled() override;
    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    bool is_in_state(std::int32_t state) const override;
    void set_rect(Rect const* requested) override;
    bool highlights_on_hover() const override;
    bool accepts_focus() override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    bool navigate(NavigationEvent const* event) override;
    IntrusivePointer<View> clone() override;
    CheckBoxView* as_check_box_view() override;
    void text_changed() override;

    IntrusivePointer<Font> font;
    Size button_size;
    Point text_offset;
    bool pressed = false;
    bool tracking = false;

    void update_size();
    void toggle();
};
}
