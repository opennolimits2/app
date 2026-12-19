#pragma once

#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_menu_item_icons.hpp"
#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/gui/gui_text_pair.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/pop_up_menu_callback.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace engine::gui {
struct MenuItemMenu;
struct MenuView;
struct PopUpMenu;

enum class MenuItemType {
    normal,
    check,
    separator,
};

struct MenuItem : GUIRectElementObject {
    MenuItem();
    ~MenuItem() override;

    bool press_if_enabled() override;
    void set_disabled_message(char const* message) override;
    char const* skin_class_name() const override;
    bool string_property(char const* name, std::string* result) override;
    virtual MenuItemMenu* as_menu_item_menu();

    MenuItemIcons icons;
    std::function<void()> action;
    MenuItemMenu* owner_menu = nullptr;
    TextPair text;
    TextPair shortcut_text;
    TextPair disabled_message;
    MenuItemType item_type = MenuItemType::normal;
    bool checked = false;
    bool separator = false;
    bool hidden = false;

    void set_shortcut_text(char const* text);
    bool set_text(char const* new_text);
    void set_text_from_string(std::string const* new_text);
    void set_text_and_identifier(char const* default_text, char const* identifier);
    bool is_selectable() const;
    bool has_submenu_items();
    void paint_highlight(Graphics* graphics, std::int32_t unit);
    void paint_submenu_arrow(Graphics* graphics, Skin* current_skin);
};

struct AddedMenuItem {
    std::uint64_t index = 0;
    MenuItem* item = nullptr;
};

struct MenuItemMenu : MenuItem {
    MenuItemMenu();
    ~MenuItemMenu() override;

    MenuItemMenu* as_menu_item_menu() override;

    std::vector<IntrusivePointer<MenuItem>> items;
    PopUpMenu* pop_up = nullptr;

    void remove_all_items();
    AddedMenuItem add_item(MenuItem* added);
    AddedMenuItem add_text_item(char const* text);
    void add_separator();
    void set_default_item(std::uint32_t index);
    std::int32_t selected_index() const;
    std::int32_t checked_index() const;
    IntrusivePointer<MenuItem> find_item(char const* identifier) const;
};

IntrusivePointer<MenuItemMenu> create_menu_item_menu();
IntrusivePointer<MenuItem> create_menu_item(char const* text);
IntrusivePointer<MenuItem> create_empty_menu_item();

}
