#include "engine/gui/gui_pop_up_menu.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstddef>
#include <cstdint>
#include <ranges>

namespace engine::gui {
MenuItemMenu::MenuItemMenu() = default;

MenuItemMenu::~MenuItemMenu() {
    remove_all_items();
}

void MenuItemMenu::remove_all_items() {
    for (auto const& entry : items) {
        entry->owner_menu = nullptr;
    }
    items.clear();
}

MenuItemMenu* MenuItemMenu::as_menu_item_menu() {
    return this;
}

AddedMenuItem MenuItemMenu::add_item(MenuItem* added) {
    ASSERT(added != nullptr);
    ASSERT(added->owner_menu == nullptr);
    auto const count = items.size();
    ASSERT(count < std::size_t((INT32_MAX) - 1));
    items.push_back(IntrusivePointer<MenuItem>::retained(added));
    added->owner_menu = this;
    return {.index = count, .item = added};
}

AddedMenuItem MenuItemMenu::add_text_item(char const* text) {
    IntrusivePointer<MenuItem> const created{new MenuItem()};
    if (text != nullptr) {
        created->text.assign(text);
    }
    return add_item(created.get());
}

void MenuItemMenu::add_separator() {
    IntrusivePointer<MenuItem> const created{new MenuItem()};
    created->separator = true;
    add_item(created.get());
}

void MenuItemMenu::set_default_item(std::uint32_t index) {
    for (std::size_t position = 0; position < items.size(); ++position) {
        items[position]->selected = index == static_cast<std::uint32_t>(position);
    }
}

IntrusivePointer<MenuItem> MenuItemMenu::find_item(char const* identifier) const {
    for (auto const& candidate : items) {
        if (candidate == nullptr) {
            continue;
        }
        if (candidate->as_gui_object()->identifier == identifier) {
            return candidate;
        }
        auto* const submenu = candidate->as_menu_item_menu();
        if (submenu == nullptr) {
            continue;
        }
        auto found = submenu->find_item(identifier);
        if (found.get() != nullptr) {
            return found;
        }
    }
    return {};
}

std::int32_t MenuItemMenu::selected_index() const {
    for (std::size_t index = 0; index < items.size(); ++index) {
        if (items[index]->selected) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

std::int32_t MenuItemMenu::checked_index() const {
    for (std::size_t index = 0; index < items.size(); ++index) {
        if (items[index]->checked) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}
}
