#pragma once

#include "engine/gui/gui_rect_element_object.hpp"

#include <cstddef>

namespace engine::gui {
struct SkinDrawElemObject : GUIRectElementObject {
    char const* skin_class_name() const override;

    char const* class_name = nullptr;
};
}
