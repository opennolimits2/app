#include "engine/gui/default_view_finder.hpp"

#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"

namespace engine::gui {
DefaultViewFinder::~DefaultViewFinder() = default;

void DefaultViewFinder::visit(View* view) {
    if (found_view != nullptr) {
        return;
    }
    if (!view->is_default_button_candidate()) {
        return;
    }
    if (found_view.get() == view) {
        return;
    }
    found_view = IntrusivePointer<View>::retained(view);
}
}
