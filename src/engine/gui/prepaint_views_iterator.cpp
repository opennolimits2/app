#include "engine/gui/prepaint_views_iterator.hpp"

#include "engine/gui/gui_view.hpp"

#include <cstdint>
#include <span>

namespace engine::gui {
void PrepaintViewsIterator::visit(View* view) {
    if ((view->flags & static_cast<std::uint32_t>(ViewFlag::visible)) == 0) {
        return;
    }
    view->prepaint();
}

bool PrepaintViewsIterator::descends_into(View* view) {
    return (view->flags & static_cast<std::uint32_t>(ViewFlag::visible)) != 0;
}
}
