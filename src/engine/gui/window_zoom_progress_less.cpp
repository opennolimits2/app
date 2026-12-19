#include "engine/gui/window_zoom_progress_less.hpp"

#include "engine/gui/gui_window.hpp"

#include <cmath>

namespace engine::gui {
bool WindowZoomProgressLess::operator()(IntrusivePointer<Window> const& left, IntrusivePointer<Window> const& right) const {
    return std::fabs(left->zoom_progress) < std::fabs(right->zoom_progress);
}
}
