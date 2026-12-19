#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/gui/view_iterator_callback.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <vector>

namespace engine::gui {
struct View;

struct FindNextFocusViewIterator : ViewIteratorCallback {
    FindNextFocusViewIterator(View* root, View* current, bool requires_focusable, bool wrapping);
    ~FindNextFocusViewIterator() override;

    View* first_view = nullptr;
    View* last_view = nullptr;
    View* previous_view = nullptr;
    View* next_view = nullptr;
    std::vector<View*> candidates;
    View* root_view = nullptr;
    View* current_view = nullptr;
    bool focusable_only = false;
    bool wraps = false;

    void begin() override;
    void visit(View* view) override;
    void end() override;
    void sort_candidates();

private:
    static Point focus_anchor(View* view);
};
}
