#include "engine/gui/gui_state.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/window_address_less.hpp"
#include "engine/renderer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace engine::gui {

namespace {

constexpr float POINTER_WARP_INSET = -7.0f;

FocusReason focus_reason(bool by_navigation, FocusReason otherwise) {
    return by_navigation ? FocusReason::navigation : otherwise;
}

std::int32_t index_of_window(WindowList const& windows, Window const* window) {
    auto const count = static_cast<std::int32_t>(windows.size());
    for (std::int32_t index = 0; index < count; ++index) {
        if (windows[static_cast<std::size_t>(index)].get() == window) {
            return index;
        }
    }
    return -1;
}

void sort_windows_by_address(WindowList& windows) {
    std::sort(windows.begin(), windows.end(), WindowAddressLess{});
}

}

void Window::focus_first_view(bool by_navigation) {
    auto* const found = find_first_focus_view(root_view.get(), false);
    if (found == nullptr) {
        return;
    }
    auto const kept = ViewReference::retained(found);
    set_focus_view(found, focus_reason(by_navigation, FocusReason::first_view));
}

void GuiState::focus_next_view(Window* window, bool by_navigation) {
    auto focus = focus_view;
    Window* focus_window = nullptr;
    if (focus.get() != nullptr) {
        focus_window = focus->window;
        if (window != nullptr) {
            if (focus_window != window) {
                window->focus_first_view(by_navigation);
                return;
            }
            auto* const found = window->find_previous_focus_view(window->root_view.get(),focus.get(), false, true);
            if (found == nullptr) {
                return;
            }
            auto const kept = ViewReference::retained(found);
            set_focus_view(found, focus_reason(by_navigation, FocusReason::previous_view));
            return;
        }
        if (focus_window != nullptr) {
            auto* const found = focus_window->find_previous_focus_view(focus_window->root_view.get(),focus.get(), false, false);
            if (found != nullptr) {
                auto const kept = ViewReference::retained(found);
                set_focus_view(found, focus_reason(by_navigation, FocusReason::previous_view));
                return;
            }
            ViewReference candidate_focus;
            WindowList copy = windows;
            sort_windows_by_address(copy);
            auto const size = static_cast<std::int32_t>(copy.size());
            auto const index = index_of_window(copy, focus_window);
            for (std::int32_t position = index + 1; position < size; ++position) {
                auto* const candidate = copy[static_cast<std::size_t>(position)].get();
                auto const held = WindowReference::retained(candidate);
                if (!candidate->accepts_focus_navigation()) {
                    continue;
                }
                auto* const last = candidate->find_last_focus_view(candidate->root_view.get(),false);
                if (last == nullptr) {
                    continue;
                }
                if (candidate_focus.get() != last) {
                    candidate_focus = ViewReference::retained(last);
                }
                break;
            }
            if (candidate_focus.get() == nullptr && size >= 1) {
                for (std::int32_t position = 0; position != size; ++position) {
                    auto* const candidate = copy[static_cast<std::size_t>(position)].get();
                    auto const held = WindowReference::retained(candidate);
                    if (!candidate->accepts_focus_navigation()) {
                        continue;
                    }
                    auto* const last = candidate->find_last_focus_view(candidate->root_view.get(),false);
                    if (last == nullptr) {
                        continue;
                    }
                    if (candidate_focus.get() != last) {
                        candidate_focus = ViewReference::retained(last);
                    }
                    break;
                }
            }
            if (candidate_focus.get() != nullptr) {
                set_focus_view(candidate_focus.get(), focus_reason(by_navigation, FocusReason::first_view));
            }
            return;
        }
    } else if (window != nullptr) {
        window->focus_first_view(by_navigation);
        return;
    }
    auto const* const end = windows.data() + windows.size();
    for (auto const* entry = windows.data(); entry != end; ++entry) {
        auto* const candidate = entry->get();
        auto const held = WindowReference::retained(candidate);
        if (!candidate->accepts_focus_navigation()) {
            continue;
        }
        auto* const last = candidate->find_last_focus_view(candidate->root_view.get(),false);
        if (last == nullptr) {
            continue;
        }
        auto const kept = ViewReference::retained(last);
        set_focus_view(last, focus_reason(by_navigation, FocusReason::first_view));
        return;
    }
}

void GuiState::focus_previous_view(Window* window, bool by_navigation) {
    auto focus = focus_view;
    Window* focus_window = nullptr;
    if (focus.get() != nullptr) {
        focus_window = focus->window;
        if (window != nullptr) {
            if (focus_window != window) {
                window->focus_first_view(by_navigation);
                return;
            }
            auto* const found = window->find_next_focus_view(window->root_view.get(),focus.get(), false, true);
            if (found == nullptr) {
                return;
            }
            auto const kept = ViewReference::retained(found);
            set_focus_view(found, focus_reason(by_navigation, FocusReason::next_view));
            return;
        }
        if (focus_window != nullptr) {
            auto* const found = focus_window->find_next_focus_view(focus_window->root_view.get(),focus.get(), false, false);
            if (found != nullptr) {
                auto const kept = ViewReference::retained(found);
                set_focus_view(found, focus_reason(by_navigation, FocusReason::next_view));
                return;
            }
            ViewReference candidate_focus;
            WindowList copy = windows;
            sort_windows_by_address(copy);
            auto const index = index_of_window(copy, focus_window);
            for (std::int32_t position = index; position >= 1; --position) {
                auto* const candidate = copy[static_cast<std::size_t>(position - 1)].get();
                auto const held = WindowReference::retained(candidate);
                if (!candidate->accepts_focus_navigation()) {
                    continue;
                }
                auto* const first = candidate->find_first_focus_view(candidate->root_view.get(),false);
                if (first == nullptr) {
                    continue;
                }
                if (candidate_focus.get() != first) {
                    candidate_focus = ViewReference::retained(first);
                }
                break;
            }
            if (candidate_focus.get() == nullptr) {
                for (auto position = static_cast<std::int64_t>(copy.size()); position != 0; --position) {
                    auto* const candidate = copy[static_cast<std::size_t>(position - 1)].get();
                    auto const held = WindowReference::retained(candidate);
                    if (!candidate->accepts_focus_navigation()) {
                        continue;
                    }
                    auto* const first = candidate->find_first_focus_view(candidate->root_view.get(),false);
                    if (first == nullptr) {
                        continue;
                    }
                    if (candidate_focus.get() != first) {
                        candidate_focus = ViewReference::retained(first);
                    }
                    break;
                }
            }
            if (candidate_focus.get() != nullptr) {
                set_focus_view(candidate_focus.get(), focus_reason(by_navigation, FocusReason::first_view));
            }
            return;
        }
    } else if (window != nullptr) {
        window->focus_first_view(by_navigation);
        return;
    }
    auto const reason = focus_reason(by_navigation, FocusReason::first_view);
    for (auto count = static_cast<std::int64_t>(windows.size()); count != 0; --count) {
        auto* const candidate = windows[static_cast<std::size_t>(count - 1)].get();
        auto const held = WindowReference::retained(candidate);
        if (!candidate->accepts_focus_navigation()) {
            continue;
        }
        auto* const first = candidate->find_first_focus_view(candidate->root_view.get(),false);
        if (first == nullptr) {
            continue;
        }
        set_focus_view(first, reason);
        return;
    }
}

void warp_pointer_to_focus_view() {
    auto const focus = retained_focus_view();
    if (focus.get() == nullptr) {
        return;
    }
    auto const origin = focus->visible_screen_end();
    auto const& viewport = viewport_storage();
    auto const& screen = screen_size_storage();
    auto const shifted_x = static_cast<float>(origin.x) + scale_factor() * POINTER_WARP_INSET;
    auto const shifted_y = static_cast<float>(origin.y) + scale_factor() * POINTER_WARP_INSET;
    auto horizontal = 1.0f;
    if (viewport.width >= 1) {
        horizontal = static_cast<float>(screen.width) / static_cast<float>(viewport.width);
    }
    auto vertical = 1.0f;
    if (viewport.height >= 1) {
        vertical = static_cast<float>(screen.height) / static_cast<float>(viewport.height);
    }
    auto const target_x = static_cast<std::int32_t>(shifted_x);
    auto const target_y = static_cast<std::int32_t>(shifted_y);
    Point const target = {.x = viewport.x + static_cast<std::int32_t>(static_cast<float>(target_x) / horizontal),
                          .y = viewport.y + static_cast<std::int32_t>(static_cast<float>(target_y) / vertical)};
    Renderer::instance()->set_cursor_position(target);
    pointer_speed = 0.0f;
    auto* const state = GuiState::instance();
    if (state == nullptr) {
        return;
    }
    GuiLayout layout{};
    if (!state->pointer_hit_for_screen(target.x, target.y, &layout)) {
        return;
    }
    if (GuiState::instance()->head_mounted != nullptr) {
        return;
    }
    state->apply_layout(&layout);
}

void warp_pointer(Point const* point) {
    auto const& viewport = viewport_storage();
    auto const& screen = screen_size_storage();
    auto horizontal = 1.0f;
    if (viewport.width >= 1) {
        horizontal = static_cast<float>(screen.width) / static_cast<float>(viewport.width);
    }
    auto vertical = 1.0f;
    if (viewport.height >= 1) {
        vertical = static_cast<float>(screen.height) / static_cast<float>(viewport.height);
    }
    Point const target = {.x = viewport.x + static_cast<std::int32_t>(static_cast<float>(point->x) / horizontal),
                          .y = viewport.y + static_cast<std::int32_t>(static_cast<float>(point->y) / vertical)};
    Renderer::instance()->set_cursor_position(target);
    pointer_speed = 0.0f;
    auto* const state = GuiState::instance();
    if (state == nullptr) {
        return;
    }
    GuiLayout layout{};
    if (!state->pointer_hit_for_screen(target.x, target.y, &layout)) {
        return;
    }
    if (GuiState::instance()->head_mounted != nullptr) {
        return;
    }
    state->apply_layout(&layout);
}

}
