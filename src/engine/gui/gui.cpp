#include "engine/gui/gui.hpp"

#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_parameters.hpp"
#include "engine/gui/gui_pointer_state.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/renderer.hpp"

#include <cmath>
#include <cstdint>

namespace engine::gui {

WindowReference* insert_window(WindowList* list, WindowReference const* position, WindowReference const& window) {
    auto const inserted = list->insert(list->begin() + (position - list->data()), window);
    return list->data() + (inserted - list->begin());
}

float scale_factor() {
    return gui_parameters().scale_factor;
}

Size& screen_size_storage() {
    return gui_parameters().layout.size;
}

Rect& viewport_storage() {
    return gui_parameters().viewport;
}

Vector2<float>& accumulated_pointer() {
    static Vector2<float> accumulated;
    return accumulated;
}

bool is_initialized() {
    return GuiState::instance() != nullptr;
}

float scale() {
    return scale_factor();
}

std::int32_t integer_scale() {
    return static_cast<std::int32_t>(std::floor(scale_factor() + 0.3f));
}

std::int32_t scaled(std::int32_t value) {
    return round_to_integer(scale_factor() * static_cast<float>(value));
}

std::int32_t unscaled(std::int32_t value) {
    return round_to_integer(static_cast<float>(value) / scale_factor());
}

void scale_value(std::int32_t const& value, std::int32_t& result) {
    result = round_to_integer(scale_factor() * static_cast<float>(value));
}

void scale_in_place(float& value) {
    value = value * scale_factor();
}

Skin* skin() {
    auto* state = GuiState::instance();
    if (state == nullptr) {
        return nullptr;
    }
    return state->skin.get();
}

View* focus_view() {
    return GuiState::instance()->focus_view.get();
}

Size* screen_size() {
    return &screen_size_storage();
}

Point gui_to_viewport(Point const& point) {
    auto const& viewport = viewport_storage();
    auto const& size = screen_size_storage();
    auto horizontal_ratio = 1.0f;
    auto vertical_ratio = 1.0f;
    if (viewport.width >= 1) {
        horizontal_ratio = static_cast<float>(size.width) / static_cast<float>(viewport.width);
    }
    if (viewport.height >= 1) {
        vertical_ratio = static_cast<float>(size.height) / static_cast<float>(viewport.height);
    }
    auto const x = static_cast<std::int32_t>(static_cast<float>(point.x) / horizontal_ratio);
    auto const y = static_cast<std::int32_t>(static_cast<float>(point.y) / vertical_ratio);
    return {.x = viewport.x + x, .y = viewport.y + y};
}

void request_repaint() {
    repaint_request_storage = true;
}

bool is_application_active() {
    return mutable_application_active == ApplicationActivation::activated;
}

void suppress_next_character() {
    character_suppressed_storage = true;
}

void update_animation_timer() {
    auto const* state = GuiState::instance();
    if (state == nullptr) {
        return;
    }
    if (!state->animation_clients.empty()) {
        return;
    }
    for (auto const& window : state->windows) {
        if (window->is_animating()) {
            return;
        }
    }
}

template <bool (View::*query)() const>
bool GuiState::focus_view_query() const {
    auto const* view = focus_view.get();
    if (view == nullptr) {
        return false;
    }
    return (view->*query)();
}

bool focus_view_can_cut() {
    return GuiState::instance()->focus_view_query<&View::can_cut>();
}

bool focus_view_can_copy() {
    return GuiState::instance()->focus_view_query<&View::can_copy>();
}

bool focus_view_can_paste() {
    return GuiState::instance()->focus_view_query<&View::can_paste>();
}

bool focus_view_can_select_all() {
    return GuiState::instance()->focus_view_query<&View::can_select_all>();
}

namespace {

bool cursor_locked() {
    return GuiState::instance()->locked_cursor != nullptr || wait_cursor_depth != 0;
}

void show_mouse_cursor(SystemCursor* cursor) {
    mouse_cursor_shape() = cursor == nullptr ? SystemCursorType::arrow : cursor->shape;
    Renderer::instance()->set_cursor(cursor == nullptr ? nullptr : cursor);
}

}

void update_mouse_cursor_at_pointer() {
    auto* const view = GuiState::instance()->mouse_over_view.get();
    GuiPointerState state;
    state.read();
    update_mouse_cursor(view, &state.position);
}

void update_mouse_cursor(View* view, Point const* screen_point) {
    if (view == nullptr) {
        if (cursor_locked()) {
            return;
        }
        mouse_cursor_shape() = SystemCursorType::arrow;
        Renderer::instance()->set_cursor(nullptr);
        return;
    }
    Point local;
    view->screen_to_view(screen_point, &local);
    IntrusivePointer<SystemCursor> cursor;
    auto const found = view->mouse_cursor(&local, &cursor);
    if (!cursor_locked()) {
        show_mouse_cursor(found ? cursor.get() : nullptr);
    }
}

std::uint32_t set_cursor_lock(SystemCursor* cursor) {
    auto* const state = GuiState::instance();
    auto* const incoming = cursor == nullptr ? nullptr : cursor;
    if (state->locked_cursor.get() != incoming) {
        state->locked_cursor = IntrusivePointer<SystemCursor>::retained(incoming);
    }
    if (wait_cursor_depth == 0) {
        show_mouse_cursor(cursor);
    }
    if (cursor == nullptr) {
        return 0;
    }
    auto const next = tracked_view_generation() + 1;
    tracked_view_generation() = next == 0 ? 1 : next;
    return tracked_view_generation();
}

std::uint32_t cursor_lock_id() {
    return tracked_view_generation();
}

void set_focus_view(View* view, FocusReason focus_reason) {
    auto* state = GuiState::instance();
    IntrusivePointer<Window> new_window;
    IntrusivePointer<View> held_view;
    if (view == nullptr) {
        if (state->focus_view == nullptr) {
            return;
        }
    } else {
        if (!view->accepts_focus()) {
            return;
        }
        auto* window = view->window;
        if (window == nullptr || !window->shown || window->fading_out) {
            return;
        }
        if (state->focus_view.get() == view) {
            return;
        }
        held_view = IntrusivePointer<View>::retained(view);
        new_window = view->retained_live_window();
    }
    if (auto* lost = state->focus_view.get(); lost != nullptr) {
        auto const old_window = lost->retained_live_window();
        {
            auto const held_lost = IntrusivePointer<View>::retained(lost);
            state->focus_view.reset();
            if (old_window != nullptr) {
                lost->focus_lost(focus_reason);
            }
        }
        if (old_window != nullptr && old_window != new_window) {
            old_window->invalidate(true, nullptr);
        }
    }
    if (new_window != nullptr && !new_window->active) {
        new_window->bring_to_front();
    }
    if (state->focus_view.get() != view) {
        state->focus_view = ViewReference::retained(view);
    }
    if (view != nullptr) {
        view->focus_gained(focus_reason);
    }
    if (new_window != nullptr) {
        new_window->refresh_after_focus_change();
        new_window->invalidate(true, nullptr);
    }
    if (focus_reason == FocusReason::navigation) {
        warp_pointer_to_focus_view();
    }
}

}
