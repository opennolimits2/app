#pragma once

#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace engine::gui {
struct ViewsAtPointIterator {
    IntrusivePointer<Window> window;
    std::int32_t depth = 0;
    Point point;

    ViewsAtPointIterator(Window* searched_window, Point const* screen_point);
    IntrusivePointer<View> next(Point* local);
};
}
