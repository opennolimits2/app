#include "engine/gui/button_view.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_button_view.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/material_shader.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace engine::gui {
ButtonView::ButtonView(char const* text) {
    set_text(text);
    flags |= static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
    flags |= static_cast<std::uint32_t>(ViewFlag::close_button);
}

void ButtonView::set_button_view_icon(FilePath const& path) {
    JobState job;
    IntrusivePointer<Bitmap> loaded;
    if (!path.text.empty()) {
        loaded = load_bitmap(job, path);
    }
    icons.set_from_bitmap(loaded.get(), 0, 0);
    invalidate_area(nullptr);
}

IntrusivePointer<View> ButtonView::clone() {
    auto created = create_button_view();
    auto* button = created.release_ownership();
    IntrusivePointer<View> result{button};
    copy_properties(button);
    return result;
}

ButtonView::ButtonView() {
    flags |= static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
    flags |= static_cast<std::uint32_t>(ViewFlag::close_button);
}

ButtonView::~ButtonView() = default;

char const* ButtonView::skin_class_name() const {
    return "buttonView";
}

ButtonView* ButtonView::as_button_view() {
    return this;
}

bool ButtonView::highlights_on_hover() const {
    return !pressed;
}

bool ButtonView::accepts_focus() {
    return enabled_view_accepts_focus(this);
}

bool ButtonView::is_in_state(std::int32_t state) const {
    if (state == static_cast<std::int32_t>(State::pressed)) {
        return pressed;
    }
    return View::is_in_state(state);
}

bool ButtonView::is_default_button_candidate() const {
    if (!View::is_default_button_candidate()) {
        return false;
    }
    auto const focused = retained_focus_view();
    if (focused.get() == nullptr) {
        return true;
    }
    return focused.get() == this || (focused->flags & static_cast<std::uint32_t>(ViewFlag::close_button)) == 0;
}

BitmapSize ButtonView::icon_size() const {
    auto const current_scale = scale();
    auto const side_inset = static_cast<std::int32_t>(current_scale * 4.0f + 0.5f);
    auto const top_inset = static_cast<std::int32_t>(current_scale * 3.0f + 0.5f);
    auto const available_width = std::max(rect.width - side_inset * 2, 1);
    auto const available_height = std::max(rect.height - (top_inset + side_inset), 1);
    auto const aspect = icons.aspect_ratio();
    if (aspect > 1.0f) {
        return {.width = available_width, .height = available_height};
    }
    if (aspect == 1.0f) {
        auto const side = std::min(available_width, available_height);
        return {.width = side, .height = side};
    }
    auto const fitted_width = static_cast<std::int32_t>(aspect * static_cast<float>(available_height) + 0.5f);
    if (fitted_width > available_width) {
        return {.width = available_width, .height = std::max(static_cast<std::int32_t>(static_cast<float>(available_width) / aspect + 0.5f), 1)};
    }
    return {.width = std::max(fitted_width, 1), .height = available_height};
}

void ButtonView::paint(Graphics* graphics) {
    View::paint(graphics);
    if (icons.source == nullptr) {
        return;
    }
    auto* const icon = icons.icon(is_enabled(), icon_size());
    if (icon == nullptr) {
        return;
    }
    auto const previous_mode = graphics->set_blend_mode(BlendMode::alpha_blend);
    auto x = (rect.width - icon->size.width) / 2;
    auto y = static_cast<std::int32_t>(scale() * 3.0f + 0.5f);
    if (pressed) {
        x = static_cast<std::int32_t>(scale() + static_cast<float>(x));
        y = static_cast<std::int32_t>(scale() + static_cast<float>(y));
    }
    graphics->draw_bitmap(x, y, icon);
    graphics->set_blend_mode(previous_mode);
}

bool ButtonView::mouse_moved(Point const* point) {
    if (!armed) {
        return true;
    }
    auto const inside = point->x >= 0 && point->y >= 0 && point->x < rect.width && point->y < rect.height;
    if (pressed != inside) {
        pressed = inside;
        invalidate_area(nullptr);
    }
    return true;
}

bool ButtonView::mouse_button(MouseButton button, bool state, Point const*, KeyModifier const*) {
    if (button != MouseButton::left) {
        return true;
    }
    if (state) {
        if (!pressed) {
            pressed = true;
            armed = true;
            invalidate_area(nullptr);
        }
        return true;
    }
    if (!armed) {
        return true;
    }
    armed = false;
    if (pressed) {
        pressed = false;
        invalidate_area(nullptr);
        press(true);
    }
    return true;
}

bool ButtonView::key_down(KeyCode key, std::int32_t, KeyAction action) {
    if (!has_focus() || !is_enabled()) {
        return false;
    }
    if (key != KeyCode::enter && key != KeyCode::return_key && key != KeyCode::space) {
        return false;
    }
    if (action == KeyAction::pressed) {
        press(false);
    }
    return true;
}

bool ButtonView::navigate(NavigationEvent const* event) {
    auto const select = event->command == NavigationCommand::select;
    if (select && event->pressed == NavigationPressState::pressed) {
        press(true);
    }
    return select;
}

bool ButtonView::activate() {
    return press(false);
}
}
