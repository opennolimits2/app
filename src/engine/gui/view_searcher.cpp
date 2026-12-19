#include "engine/gui/view_searcher.hpp"

#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/view_iterator_callback.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {
ViewSearcher::ViewSearcher(char const* searched_identifier) : identifier(searched_identifier) {}

ViewSearcher::~ViewSearcher() = default;

void ViewSearcher::visit(View* view) {
    if (found_view != nullptr) {
        return;
    }
    if (view->identifier != identifier) {
        return;
    }
    found_view = IntrusivePointer<View>::retained(view);
    continues = false;
}
}
