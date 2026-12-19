#pragma once

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_batches.hpp"
#include "engine/scalar_math.hpp"

#include <memory>
#include <string>

namespace engine::gui {
struct WindowListSnapshot {
    std::unique_ptr<WindowList> list;

    WindowListSnapshot() = default;
    WindowListSnapshot(WindowListSnapshot&&) noexcept = default;
    WindowListSnapshot& operator=(WindowListSnapshot&&) = delete;

    ~WindowListSnapshot();
};
}
