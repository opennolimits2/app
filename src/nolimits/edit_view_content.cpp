#include "nolimits/edit_view_content.hpp"

#include "engine/frame_buffer.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_pointer_state.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/common_view.hpp"
#include "nolimits/edit_view.hpp"
#include "nolimits/edit_view_input.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_intern.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/play_frame.hpp"

#include <cstdint>

namespace nolimits {
EditViewContent::EditViewContent() {
    flags |= static_cast<std::uint32_t>(engine::gui::ViewFlag::focusable);
    apply_current_skin();
}

bool EditViewContent::mouse_cursor(engine::gui::Point const*, engine::IntrusivePointer<engine::gui::SystemCursor>* cursor) {
    auto* const edit_view = owner;
    if (edit_view == nullptr) {
        return false;
    }
    engine::IntrusivePointer<engine::gui::SystemCursor> created;
    if (edit_view->dragged) {
        created = engine::gui::SystemCursor::for_type(engine::gui::SystemCursorType::closed_hand);
    } else if (auto* const editor = editor_instance.get(); editor != nullptr) {
        created = editor->view_cursor();
    }
    cursor->reset(created.release_ownership());
    return true;
}

bool EditViewContent::mouse_moved(engine::gui::Point const* point) {
    engine::gui::Point parent_position;
    parent_scroll_position(&parent_position);
    auto* const edit_view = owner;
    if (edit_view == nullptr) {
        return false;
    }
    if (edit_view->dragging == 0) {
        editor_instance->view_mouse_moved(edit_view, point);
        return true;
    }
    engine::gui::Rect visible;
    edit_view->content_view->visible_rect(&visible);
    engine::gui::Point const delta = {.x = point->x - visible.x, .y = point->y - visible.y};
    auto const anchor = edit_view->drag_anchor;
    if (anchor.x == delta.x && anchor.y == delta.y) {
        return true;
    }
    edit_view->dragged = true;
    edit_view->pan_orthogonal({.x = static_cast<float>(anchor.x - delta.x), .y = static_cast<float>(delta.y - anchor.y)}, false);
    edit_view->drag_anchor = delta;
    return true;
}

bool EditViewContent::mouse_button(engine::MouseButton button, bool down, engine::gui::Point const* point, engine::KeyModifier const* modifiers) {
    set_focused(true);
    auto* const edit_view = owner;
    if (edit_view == nullptr) {
        return false;
    }
    auto const copied_modifiers = *modifiers;
    edit_view->handle_mouse_button(button, down ? engine::gui::ButtonAction::pressed : engine::gui::ButtonAction::released, point, &copied_modifiers);
    return true;
}

bool EditViewContent::mouse_double_click(engine::MouseButton button, engine::gui::Point const* point) {
    auto* const edit_view = owner;
    if (edit_view == nullptr) {
        return false;
    }
    engine::gui::set_focus_view(edit_view, engine::gui::FocusReason::pointer);
    return editor_instance->view_double_click(edit_view, static_cast<std::int32_t>(button), point);
}

bool EditViewContent::mouse_wheel(engine::gui::WheelMotion const* motion) {
    auto* const edit_view = owner;
    if (edit_view == nullptr) {
        return false;
    }
    auto const position = engine::gui::GuiPointerState::current_position();
    engine::gui::Point anchor;
    screen_to_view(&position, &anchor);
    return edit_view->handle_mouse_wheel(motion, &anchor);
}

bool EditViewContent::key_down(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action) {
    if (owner == nullptr) {
        return false;
    }
    auto const position = engine::gui::GuiPointerState::current_position();
    engine::gui::Point local;
    screen_to_view(&position, &local);
    return editor_instance->view_key_down(owner, static_cast<std::int32_t>(key), scan_code, static_cast<std::int32_t>(action), &local);
}

bool EditViewContent::gesture(std::uint32_t gesture, engine::gui::Point const* point, float amount) {
    auto* const edit_view = owner;
    if (edit_view == nullptr) {
        return false;
    }
    return edit_view->handle_gesture(static_cast<GestureAction>(gesture), amount, point);
}

bool EditViewContent::accepts_focus() {
    return true;
}

void EditViewContent::paint(engine::gui::Graphics*) {
}

void EditViewContent::invalidate(engine::gui::Point const*, engine::gui::Size const*) {
    if (owner == nullptr) {
        return;
    }
    owner->invalidated = 1;
}

void EditViewContent::prepaint() {
    engine::gui::Rect rect;
    if (visible_rect(&rect)) {
        validate_rect(&rect);
    }
}
}
