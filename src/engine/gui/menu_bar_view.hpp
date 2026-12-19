#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/pop_up_menu_callback.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <functional>
#include <vector>

namespace engine::gui {
struct PopUpMenu;
struct MenuItem;
struct MenuItemMenu;

struct MenuBarView : View, PopUpMenuCallback {
    struct MenuBarMenu;

    MenuBarView();
    ~MenuBarView() override;

    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    void focus_lost(FocusReason reason) override;
    void focus_gained(FocusReason reason) override;
    bool accepts_focus() override;
    Rect visible_screen_rect() const override;
    Point visible_screen_end() const override;
    void paint(Graphics* graphics) override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    bool character_typed(std::uint32_t character) override;
    bool navigate(NavigationEvent const* event) override;
    MenuBarView* as_menu_bar_view() override;
    void broadcast_extra_views(GUIObjectIteratorCallback* callback) override;
    void remember_activated_item(MenuItem* item) override;
    void open_previous_menu() override;
    void open_next_menu() override;

    std::vector<IntrusivePointer<MenuBarMenu>> menus;
    PopUpMenu* pop_up = nullptr;
    Insets item_insets;
    std::int32_t open_index = -1;
    std::int32_t pending_open_index = -1;
    std::int32_t highlighted_index = -1;
    IntrusivePointer<GUIObject> focus_target;
    IntrusivePointer<MenuItem> disabled_item;

    void add_menu(MenuItemMenu* menu);
    void layout();
    void open_menu(std::int32_t menu_index, std::int32_t item_index);
    IntrusivePointer<MenuItem> find_menu_item(char const* identifier);
    std::int32_t menu_index_at(Point const* point) const;
};
}
