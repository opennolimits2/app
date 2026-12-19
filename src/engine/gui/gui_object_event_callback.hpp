#pragma once

#include "engine/gui/gui_event.hpp"
#include "engine/ref_object.hpp"

namespace engine::gui {
struct GUIObjectEventCallback : RefObject {
    virtual bool handle_object_event(GUIObject* source, ObjectEventData const* data) = 0;
};
}
