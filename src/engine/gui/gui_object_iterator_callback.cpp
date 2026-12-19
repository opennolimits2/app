#include "engine/gui/gui_object_iterator_callback.hpp"

#include "engine/gui/gui_view.hpp"

namespace engine::gui {
void GUIObjectIteratorCallback::begin() {}

void GUIObjectIteratorCallback::end() {}

bool GUIObjectIteratorCallback::descends_into(View*) {
    return true;
}
}
