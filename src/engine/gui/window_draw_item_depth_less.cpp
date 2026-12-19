#include "engine/gui/window_draw_item_depth_less.hpp"

#include "engine/gui/gui_sorting.hpp"

namespace engine::gui {
bool WindowDrawItemDepthLess::operator()(WindowDrawItem const& left, WindowDrawItem const& right) const {
    return left.depth < right.depth;
}
}
