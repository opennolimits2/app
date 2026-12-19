#pragma once

#include "engine/gui/gui_rect_element_object.hpp"

namespace engine::gui {
struct SelectionGUIRectElementObject : GUIRectElementObject {
    SelectionGUIRectElementObject();

    char const* skin_class_name() const override;

    bool selection_focused = false;
};
}
