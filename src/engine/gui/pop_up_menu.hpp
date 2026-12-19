#pragma once

#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/pop_up_menu_callback.hpp"
#include "engine/gui/scroll_view.hpp"

#include <cstdint>
#include <functional>
#include <memory>

namespace engine::gui {
struct MenuItemMenu;
struct MenuView;
struct PopUpMenu;

struct PopUpMenuOptions {
    bool focused = false;
    bool activates_disabled_items = false;
    bool wide = false;
    bool submenu = false;
    bool opened_by_controller = false;
};

struct PopUpMenu {
    std::function<void(std::int32_t index, MenuItem* item)> item_activated;
    IntrusivePointer<MenuItemMenu> menu;
    IntrusivePointer<Window> window;
    IntrusivePointer<MenuView> view;
    IntrusivePointer<ScrollView> scroll_view;
    PopUpMenuCallback* owner = nullptr;
    std::unique_ptr<PopUpMenu> child;
    PopUpMenu* parent = nullptr;
    std::int32_t selected_index = 0;
    std::int32_t requested_submenu_index = 0;
    std::int32_t open_submenu_index = 0;
    std::uint32_t hover_time = 0;
    std::uint32_t leave_time = 0;
    std::int32_t hover_submenu_index = 0;
    std::uint32_t open_time = 0;
    bool activates_disabled_items = false;
    bool opened_by_controller = false;
    bool submenu_close_pending = false;
    bool dismissed = false;
    bool enlarged = false;
    bool stays_open = false;

    PopUpMenu(MenuItemMenu* shown_menu, PopUpMenuCallback* callback_owner, PopUpMenuOptions const& options);
    PopUpMenu(PopUpMenu const&) = delete;
    PopUpMenu& operator=(PopUpMenu const&) = delete;
    ~PopUpMenu();
    std::int32_t show(std::int32_t placement, Point const* position);
    void finish(std::int32_t index, bool is_dismissed);
    void enlarge();
    void open_submenu(std::int32_t index, std::int32_t first_selection, bool by_controller);
    bool handle_object_event(GUIObject* source, ObjectEventData const* data);
    bool handle_window_event(Window* source, WindowEvent type, std::int32_t argument, Variant const* first, Variant const* second);
    Size fit_to_screen(Point& position) const;
    MenuItem* item_at(std::int32_t index) const;
    void request_left();
    void request_right();
    void close_open_submenu();
};
}
