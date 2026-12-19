#include "engine/gui/focus_border.hpp"

#include "engine/gui/gui_skin.hpp"

namespace engine::gui {
char const* FocusBorder::skin_class_name() const {
    return "focusBorder";
}

void FocusBorder::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    GUIRectElementObject::apply_skin_style(skin, skin_class, style);
    style->find_insets("viewInsets", &view_insets, true);
}
}
