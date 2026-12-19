#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace engine::gui {
struct TabView : View {
    struct TabElement;

    TabView();
    ~TabView() override;

    void repaint() override;
    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    bool add_child_view(IntrusivePointer<View> const* child) override;
    bool remove_child_view(View* child) override;
    void set_integer_value(std::int32_t index) override;
    bool accepts_focus() override;
    Rect visible_screen_rect() const override;
    Point visible_screen_end() const override;
    void paint(Graphics* graphics) override;
    void size_changed(Size const* size) override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    bool navigate(NavigationEvent const* event) override;
    TabView* as_tab_view() override;

    std::vector<IntrusivePointer<TabElement>> tabs;
    std::int32_t minimum_tab_width = 0;
    std::int32_t tab_height = 0;
    std::int32_t tab_offset_x = 0;
    std::int32_t tab_scroll_offset = 0;
    IntrusivePointer<Font> font;
    IntrusivePointer<Font> skin_font;
    std::string font_name;
    std::int32_t pressed_tab = -1;
    bool pressed_inside = false;

    void set_font_name(char const* name);
    void select_tab(std::int32_t index);
    void select_previous_tab();
    void select_next_tab();
    void set_tab_scroll_offset(std::int32_t offset);
    void refresh_selection();
    std::int32_t tab_count() const;
    std::int32_t valid_tab_selection();
    std::int32_t index_of_tab(View const* tab) const;
};
}
