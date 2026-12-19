#pragma once

#include "engine/gui/gui_sorting.hpp"

namespace engine::gui {
struct WindowDrawItemDepthLess {
    bool operator()(WindowDrawItem const& left, WindowDrawItem const& right) const;
};
}
