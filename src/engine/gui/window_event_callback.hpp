#pragma once

#include "engine/gui/gui_event.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>

namespace engine::gui {
struct Window;

struct WindowEventCallback : RefObject {
    virtual bool handle_window_event(Window* source, WindowEvent type, std::int32_t argument, Variant const* first, Variant const* second) = 0;
};
}
