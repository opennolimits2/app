#include "engine/gui/gui_state.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/window_list_snapshot.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace engine::gui {
namespace {

template <typename Object>
void assign_retained(IntrusivePointer<Object>& target, Object* replacement) {
    if (replacement != target.get()) {
        target = IntrusivePointer<Object>::retained(replacement);
    }
}
}

bool GuiState::move_first_matching_window(std::size_t start, std::int32_t count, bool (*matches)(WindowStyle style)) {
    for (auto index = start;;) {
        auto window = WindowReference::retained(windows[index].get());
        if (matches(window->style)) {
            for (auto position = index; position > start; --position) {
                windows[position] = windows[position - 1];
            }
            assign_retained(windows[start], window.get());
            return true;
        }
        ++index;
        if (static_cast<std::int32_t>(index) >= count) {
            return false;
        }
    }
}

bool GuiState::press_window_at(WindowReference& target, PointerInput const& input, MouseButton button, float depth) {
    auto blocked = false;
    auto snapshot = window_list_snapshot();
    auto const& list = *snapshot.list;
    for (auto entry = list.end(); entry != list.begin();) {
        auto* window = (--entry)->get();
        if (!window->requests_repaint || !window->shown) {
            continue;
        }
        if (blocked && !window->has_style(WindowStyle::reachable_under_modal)) {
            continue;
        }
        if (window->has_style(WindowStyle::input_filter) && window->fire_input_event(EventType::mouse_button, &input)) {
            return true;
        }
        if (window->matches_depth(depth) && window->contains_screen_point(input.point)) {
            assign_retained(captured_windows[static_cast<std::size_t>(button)], window);
            assign_retained(target, window);
            return blocked;
        }
        if (window->active) {
            blocked = blocked || window->has_style(WindowStyle::modal);
        }
    }
    return false;
}

bool GuiState::release_window_at(WindowReference& target, PointerInput const& input, MouseButton button, float depth) {
    WindowReference candidate;
    auto filtered = false;
    if (auto& captured = captured_windows[static_cast<std::size_t>(button)]; captured.get() != nullptr) {
        candidate = WindowReference::retained(captured.get());
        captured = WindowReference{};
        auto* window = candidate.get();
        if (window->requests_repaint && window->shown && window->has_style(WindowStyle::input_filter) &&
            window->fire_input_event(EventType::mouse_button, &input)) {
            candidate = WindowReference{};
            filtered = true;
        }
    } else {
        auto snapshot = window_list_snapshot();
        auto const& list = *snapshot.list;
        for (auto entry = list.end(); entry != list.begin();) {
            auto* window = (--entry)->get();
            assign_retained(candidate, window);
            if (!window->requests_repaint || !window->shown) {
                continue;
            }
            if (window->has_style(WindowStyle::input_filter) && window->fire_input_event(EventType::mouse_button, &input)) {
                candidate = WindowReference{};
                filtered = true;
                break;
            }
            if (!window->matches_depth(depth) || !candidate->contains_screen_point(input.point)) {
                candidate = WindowReference{};
                continue;
            }
            break;
        }
    }
    if (candidate.get() != nullptr) {
        assign_window_reference(target, candidate);
        candidate = WindowReference{};
    }
    return filtered;
}

WindowReference& assign_window_reference(WindowReference& target, WindowReference const& source) {
    assign_retained(target, source.get());
    return target;
}

ViewReference& assign_view_reference(ViewReference& target, ViewReference const& source) {
    assign_retained(target, source.get());
    return target;
}

void sort_windows_by_layer() {
    auto const count = static_cast<std::int32_t>(GuiState::instance()->windows.size());
    if (count < 1) {
        return;
    }
    for (std::size_t start = 0; start != static_cast<std::uint32_t>(count); ++start) {
        auto const moved =
            GuiState::instance()->move_first_matching_window(start, count, [](WindowStyle style) { return has_flag(style, WindowStyle::base_window); }) ||
            GuiState::instance()->move_first_matching_window(start, count, [](WindowStyle style) { return !has_flag(style, WindowStyle::topmost); });
        if (!moved) {
            return;
        }
    }
}

ViewReference retained_focus_view() {
    return GuiState::instance()->focus_view;
}

ViewReference retained_mouse_capture_view() {
    auto* state = GuiState::instance();
    if (state == nullptr) {
        return {};
    }
    return ViewReference::retained(state->mouse_capture_view.get());
}

View* mouse_capture_view() {
    auto* state = GuiState::instance();
    if (state == nullptr) {
        return nullptr;
    }
    return state->mouse_capture_view.get();
}

void set_mouse_capture_view(View* view) {
    auto* state = GuiState::instance();
    if (state == nullptr) {
        return;
    }
    assign_retained(state->mouse_capture_view, view);
}

TooltipState& tooltip_state() {
    static TooltipState state;
    return state;
}

Point& tooltip_position() {
    static Point position;
    return position;
}
}
