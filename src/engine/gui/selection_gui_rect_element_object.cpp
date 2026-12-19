#include "engine/gui/selection_gui_rect_element_object.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_skin.hpp"

namespace engine::gui {
SelectionGUIRectElementObject::SelectionGUIRectElementObject() {
    selection_focused = true;
    if (auto* const current = skin(); current != nullptr) {
        apply_skin(current);
    }
}

char const* SelectionGUIRectElementObject::skin_class_name() const {
    return !selection_focused ? "selection_nf" : "selection";
}
}
