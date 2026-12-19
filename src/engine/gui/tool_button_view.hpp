#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_menu_item_icons.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {
struct ToolButtonView : View {
    ToolButtonView();
    ~ToolButtonView() override;

    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    void paint(Graphics* graphics) override;
    bool mouse_button(MouseButton button, bool state, Point const* point, KeyModifier const* modifiers) override;
    IntrusivePointer<View> clone() override;
    ToolButtonView* as_tool_button_view() override;

    MenuItemIcons icons;
    IntrusivePointer<Font> font;
    std::uint32_t disabled_color = 0;
    std::uint32_t disabled_shadow_color = 0;
    bool toggles = false;

    void set_icon(engine::Bitmap* source);
};
}
