#pragma once

#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace engine::gui {
struct GUIRectElementObject : GUIObject {
    GUIRectElementObject();

    void set_enabled(bool enable) override;
    bool is_enabled() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    bool is_in_state(std::int32_t state) const override;
    std::int32_t integer_property(char const* name) const override;

    Rect rect;
    bool enabled = true;
    bool visible = true;
    bool pressed = false;
    bool hovered = false;
    bool selected = false;
    bool focused = false;
    bool repaints_on_hover = false;
    bool enabled_when_active = false;

    GUIObject* as_gui_object();
    void paint(Graphics* graphics);
    bool in_active_window() const;
    void place_element(std::int32_t x, std::int32_t y, Graphics* graphics);
};
}
