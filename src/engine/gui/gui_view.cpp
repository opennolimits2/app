#include "engine/gui/gui_view.hpp"

namespace engine::gui {

bool is_focus_candidate(View* view, View* container) {
    if (!view->accepts_focus()) {
        return false;
    }
    if (!container->contains_view(view)) {
        return false;
    }
    if (!view->is_shown()) {
        return false;
    }
    Rect visible;
    return view->visible_rect(&visible);
}

}
