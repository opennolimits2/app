#pragma once

#include "engine/gui/gui_rect_element_object.hpp"

namespace engine::gui {
struct FocusBorder : GUIRectElementObject {
    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;

    Insets view_insets;
};
}
