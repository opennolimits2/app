#include "engine/gui/window_address_less.hpp"

#include "engine/gui/gui_window.hpp"

namespace engine::gui {
bool WindowAddressLess::operator()(IntrusivePointer<Window> const& left, IntrusivePointer<Window> const& right) const {
    return left.get() < right.get();
}
}
