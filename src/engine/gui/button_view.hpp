#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_menu_item_icons.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {
struct ButtonView : View {
    ButtonView();
    explicit ButtonView(char const* text);
    ~ButtonView() override;

    char const* skin_class_name() const override;
    bool is_in_state(std::int32_t state) const override;
    bool highlights_on_hover() const override;
    bool is_default_button_candidate() const override;
    bool accepts_focus() override;
    void paint(Graphics* graphics) override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool state, Point const* point, KeyModifier const* modifiers) override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    bool navigate(NavigationEvent const* event) override;
    bool activate() override;
    IntrusivePointer<View> clone() override;
    ButtonView* as_button_view() override;

    MenuItemIcons icons;
    bool pressed = false;
    bool armed = false;

    BitmapSize icon_size() const;
    void set_button_view_icon(FilePath const& path);
};
}
