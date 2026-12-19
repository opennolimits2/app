#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace engine::gui {
struct ListItem {
    ListItem();
    explicit ListItem(char const* new_text);
    explicit ListItem(std::string const& new_text);

    IntrusivePointer<RefObject> user_object;
    IntrusivePointer<RefObject> normal_element;
    IntrusivePointer<RefObject> selected_element;
    std::string text;
    std::wstring wide_text;
    std::string tooltip;
    Rect rect;
    bool selected = false;
    bool selected_image_blended = true;
    bool image_blended = true;
    bool separator = false;

    static std::unique_ptr<ListItem> create_with_text(std::string const* text);
    void set_user_object(RefObject* object);
    void set_image(RefObject* image, bool blended);
    void set_selected_image(RefObject* image, bool blended);
    IntrusivePointer<RefObject> retained_image() const;
    IntrusivePointer<RefObject> retained_selected_image() const;
};
}
