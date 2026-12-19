#include "engine/gui/gui_rect_element_object.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"

#include <cstdint>
#include <cstring>
#include <ranges>
#include <string>

namespace engine::gui {
bool GUIRectElementObject::in_active_window() const {
    if (!is_application_active()) {
        return false;
    }
    auto const* window = containing_window();
    return window != nullptr && window->active;
}

GUIObject* GUIRectElementObject::as_gui_object() {
    return this;
}

bool GUIRectElementObject::is_in_state(std::int32_t state) const {
    switch (static_cast<State>(state)) {
    case State::enabled:
        if (enabled_when_active) {
            return enabled && is_application_active();
        }
        return enabled;
    case State::disabled:
        if (enabled_when_active) {
            return !enabled || !is_application_active();
        }
        return !enabled;
    case State::pressed:
        return pressed;
    case State::selected:
        return selected;
    case State::focused:
        return focused;
    case State::mouse_over:
        return hovered;
    case State::active:
        return in_active_window();
    case State::inactive:
        if (!is_application_active()) {
            return true;
        }
        return !in_active_window();
    case State::linear_blending:
        return true;
    case State::window_shadows: {
        auto const* window = containing_window();
        return window != nullptr && !has_flag(window->style, WindowStyle::without_shadow);
    }
    default:
        return false;
    }
}

std::int32_t GUIRectElementObject::integer_property(char const* name) const {
    if (std::strcmp(name, "width") == 0) {
        return rect.width;
    }
    if (std::strcmp(name, "height") == 0) {
        return rect.height;
    }
    return 0;
}

void GUIRectElementObject::paint(Graphics* graphics) {
    if (!visible) {
        return;
    }
    Point const offset = {.x = rect.x, .y = rect.y};
    graphics->push_translation(&offset);
    auto* current = skin();
    if (current != nullptr) {
        auto const* skin_class = current->find_class(skin_class_name());
        if (skin_class != nullptr) {
            auto const& style_name = as_gui_object()->skin_style_name;
            auto const* style = skin_class->find_style(style_name.empty() ? "standard" : style_name.c_str());
            if (style != nullptr) {
                style->draw(graphics, current, as_gui_object());
            }
        }
    }
    graphics->pop_translation();
}

void GUIRectElementObject::place_element(std::int32_t x, std::int32_t y, Graphics* graphics) {
    rect.x = x;
    rect.y = y;
    paint(graphics);
}

void GUIRectElementObject::set_enabled(bool enable) {
    enabled = enable;
}

bool GUIRectElementObject::is_enabled() const {
    return enabled;
}

void GUIRectElementObject::apply_skin_style(Skin*, SkinClass*, SkinStyle const* style) {
    repaints_on_hover = style->repaints_on_hover;
}

GUIRectElementObject::GUIRectElementObject() = default;
}
