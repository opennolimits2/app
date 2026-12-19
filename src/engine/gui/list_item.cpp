#include "engine/gui/list_item.hpp"

#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/ref_object.hpp"
#include "engine/wide_text.hpp"

#include <memory>
#include <string>

namespace engine::gui {
ListItem::ListItem() = default;

ListItem::ListItem(char const* new_text) : text(new_text) {
    assign_wide_from_utf8(wide_text, text.c_str());
}

ListItem::ListItem(std::string const& new_text) : text(new_text) {
    assign_wide_from_utf8(wide_text, text.c_str());
}

std::unique_ptr<ListItem> ListItem::create_with_text(std::string const* new_text) {
    return std::make_unique<ListItem>(*new_text);
}

IntrusivePointer<RefObject> ListItem::retained_image() const {
    return IntrusivePointer<RefObject>::retained(normal_element.get());
}

IntrusivePointer<RefObject> ListItem::retained_selected_image() const {
    return IntrusivePointer<RefObject>::retained(selected_element.get());
}

void ListItem::set_user_object(RefObject* object) {
    if (user_object.get() != object) {
        user_object = IntrusivePointer<RefObject>::retained(object);
    }
}

void ListItem::set_image(RefObject* image, bool blended) {
    if (normal_element.get() != image) {
        normal_element = IntrusivePointer<RefObject>::retained(image);
    }
    image_blended = blended;
}

void ListItem::set_selected_image(RefObject* image, bool blended) {
    if (selected_element.get() != image) {
        selected_element = IntrusivePointer<RefObject>::retained(image);
    }
    selected_image_blended = blended;
}
}
