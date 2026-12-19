#pragma once

#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/view_iterator_callback.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <cstdint>
#include <typeinfo>

namespace engine {
struct JobState;
}

namespace nolimits {
struct Ride;

struct LabelForegroundAssigner : engine::gui::ViewIteratorCallback {
    void visit(engine::gui::View* view) override;
};


bool ride_control_event(Ride* ride, engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
}
