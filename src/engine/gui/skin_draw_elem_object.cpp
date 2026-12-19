#include "engine/gui/skin_draw_elem_object.hpp"

#include "engine/gui/gui_classes.hpp"

namespace engine::gui {
char const* SkinDrawElemObject::skin_class_name() const {
    return class_name;
}
}
