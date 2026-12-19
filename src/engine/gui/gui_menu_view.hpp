#pragma once

#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::gui {
struct Graphics;
struct SkinClass;
struct SkinStyle;

constexpr std::int32_t MENU_ACTIVATION_SELECT_FIRST = 1 << 0;
constexpr std::int32_t MENU_ACTIVATION_BY_CONTROLLER = 1 << 1;

struct MenuView : View {
    MenuView(MenuItemMenu* shown_menu, bool shown_as_submenu);
    ~MenuView() override;

    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    bool accepts_focus() override;
    Rect visible_screen_rect() const override;
    void paint(Graphics* graphics) override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    bool character_typed(std::uint32_t character) override;
    bool navigate(NavigationEvent const* event) override;

    IntrusivePointer<MenuItemMenu> menu;
    IntrusivePointer<Font> font;
    Insets item_insets;
    std::int32_t separator_height = 1;
    Insets border_insets;
    std::int32_t shortcut_offset = 0;
    std::int32_t icon_size = 0;
    std::array<std::uint32_t, 5> text_colors{0xff000000, 0xff000000, 0xff000000, 0xff000000, 0xff000000};
    std::int32_t highlighted_index = -1;
    bool submenu = false;

    void update_layout();
    void set_item_insets(Insets const* insets);
    void item_screen_rect(std::int32_t index, Rect* result) const;
    std::int32_t item_index_at(Point const* point) const;
    void set_highlighted_selectable(std::int32_t index);
    void set_highlighted(std::int32_t index);
    void clear_highlight();
    void activate_item(std::int32_t index, bool select_first, bool by_controller);
    void cancel_menu();
    void select_next_item();
    void paint_item_text(Graphics* graphics, MenuItem* item, bool has_icon) const;
    void fire_menu_event(ViewEvent type, std::int32_t argument);
    void select_previous_item();
};

IntrusivePointer<MenuView> create_menu_view(MenuItemMenu* menu, bool submenu);
}
