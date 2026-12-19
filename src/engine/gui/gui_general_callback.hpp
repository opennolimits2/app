#pragma once

#include "engine/gui/gui_event.hpp"
#include "engine/ref_object.hpp"

namespace engine::gui {
struct GuiGeneralCallback : RefObject {
    virtual void invoke() = 0;
};
}
