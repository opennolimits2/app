#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <functional>
#include <string>

namespace engine::gui {
struct SpinButtonView : View {
    struct UpButton;
    struct DownButton;

    SpinButtonView();
    ~SpinButtonView() override;

    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    SpinButtonView* as_spin_button_view() override;

    std::string buddy_identifier;
    IntrusivePointer<UpButton> up_button;
    IntrusivePointer<DownButton> down_button;
    bool up_pressed = false;
    bool down_pressed = false;

    void set_buddy_identifier(char const* identifier);
    void step_buddy(bool up);
};
}
