#include "engine/gui/find_next_focus_view_iterator.hpp"

#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/localization.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::gui {
namespace {
constexpr std::int32_t FOCUS_ROW_HEIGHT = 5;

struct FocusSortEntry {
    View* view = nullptr;
    Point position;
};

struct FocusSortLess {
    std::vector<FocusSortEntry> const& entries;

    Point entry_position(View* view) const {
        auto const entry = std::lower_bound(entries.begin(), entries.end(), view, [](FocusSortEntry const& candidate, View* searched) {
            return candidate.view < searched;
        });
        return entry->position;
    }

    bool operator()(View* left, View* right) const {
        auto const left_position = entry_position(left);
        auto const right_position = entry_position(right);
        if (left_position.y < right_position.y) {
            return true;
        }
        return left_position.y == right_position.y && left_position.x < right_position.x;
    }
};
}

Point FindNextFocusViewIterator::focus_anchor(View* view) {
    auto* parent = view->parent_view;
    if (view->has_focus_position && parent != nullptr) {
        Point anchor = view->focus_position;
        parent->view_to_screen(&anchor, &anchor);
        view->screen_to_view(&anchor, &anchor);
        return anchor;
    }
    Rect visible;
    if (!view->visible_rect(&visible)) {
        return {};
    }
    Point anchor = {.x = visible.x, .y = visible.y};
    if (parent == nullptr) {
        return anchor;
    }
    view->view_to_screen(&anchor, &anchor);
    parent->screen_to_view(&anchor, &anchor);
    anchor.y = (anchor.y / FOCUS_ROW_HEIGHT) * FOCUS_ROW_HEIGHT;
    parent->view_to_screen(&anchor, &anchor);
    view->screen_to_view(&anchor, &anchor);
    return anchor;
}

FindNextFocusViewIterator::FindNextFocusViewIterator(View* root, View* current, bool requires_focusable, bool wrapping)
    : root_view(root),
      current_view(current),
      focusable_only(requires_focusable),
      wraps(wrapping) {}

FindNextFocusViewIterator::~FindNextFocusViewIterator() = default;

void FindNextFocusViewIterator::begin() {
    last_view = nullptr;
    first_view = nullptr;
    next_view = nullptr;
    previous_view = nullptr;
    candidates.clear();
}

void FindNextFocusViewIterator::visit(View* view) {
    if (!view->accepts_focus() || !root_view->contains_view(view)) {
        return;
    }
    if (focusable_only && (view->flags & static_cast<std::uint32_t>(ViewFlag::focusable)) == 0) {
        return;
    }
    Rect visible;
    if (!view->is_shown() || !view->visible_rect(&visible)) {
        return;
    }
    candidates.push_back(view);
}

void FindNextFocusViewIterator::sort_candidates() {
    std::vector<FocusSortEntry> entries;
    entries.reserve(candidates.size());
    for (auto* view : candidates) {
        auto const anchor = focus_anchor(view);
        Point position;
        view->view_to_screen(&anchor, &position);
        auto const entry = std::lower_bound(entries.begin(), entries.end(), view,
                                            [](FocusSortEntry const& candidate, View* searched) { return candidate.view < searched; });
        if (entry != entries.end() && entry->view == view) {
            entry->position = position;
            continue;
        }
        entries.insert(entry, {.view = view, .position = position});
    }
    std::sort(candidates.begin(), candidates.end(), FocusSortLess{.entries = entries});
}

void FindNextFocusViewIterator::end() {
    sort_candidates();
    auto* const first = candidates.data();
    auto* const last = first + candidates.size();
    if (first == last) {
        return;
    }
    auto* const front = *first;
    first_view = front;
    auto* const back = last[-1];
    last_view = back;
    if (current_view == nullptr) {
        return;
    }
    for (auto* entry = first; entry != last; ++entry) {
        if (*entry != current_view) {
            continue;
        }
        if (entry != first) {
            previous_view = entry[-1];
        }
        if (entry + 1 != last) {
            next_view = entry[1];
        }
        break;
    }
    if (!wraps) {
        return;
    }
    if (next_view == nullptr) {
        next_view = front;
    }
    if (previous_view == nullptr) {
        previous_view = back;
    }
}
}
