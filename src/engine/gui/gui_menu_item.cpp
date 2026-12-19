#include "engine/gui/gui_pop_up_menu.hpp"

#include "engine/gui/gui_event.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {

IntrusivePointer<MenuItemMenu> create_menu_item_menu() {
    return IntrusivePointer<MenuItemMenu>{new MenuItemMenu()};
}

IntrusivePointer<MenuItem> create_menu_item(char const* text) {
    auto* const created = new MenuItem();
    IntrusivePointer<MenuItem> item{created};
    if (text != nullptr) {
        created->text.assign(text);
    }
    return item;
}

IntrusivePointer<MenuItem> create_empty_menu_item() {
    return IntrusivePointer<MenuItem>{new MenuItem()};
}

}
