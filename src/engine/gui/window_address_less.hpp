#pragma once

#include "engine/intrusive_pointer.hpp"

namespace engine::gui {
struct Window;

struct WindowAddressLess {
    bool operator()(IntrusivePointer<Window> const& left, IntrusivePointer<Window> const& right) const;
};
}
