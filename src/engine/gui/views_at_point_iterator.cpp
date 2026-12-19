#include "engine/gui/views_at_point_iterator.hpp"

#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {
IntrusivePointer<View> ViewsAtPointIterator::next(Point* local) {
    auto result = window->find_view_at_screen(depth, &depth, &point, &local->x, &local->y);
    if (result.get() != nullptr) {
        depth = depth - 1;
    }
    return result;
}

ViewsAtPointIterator::ViewsAtPointIterator(Window* searched_window, Point const* screen_point)
    : window(IntrusivePointer<Window>::retained(searched_window)), depth(-1), point(*screen_point) {
}
}
