#include "engine/gui/view_iterator_callback.hpp"

#include "engine/gui/gui_view.hpp"

namespace engine::gui {
void ViewIteratorCallback::begin() {}

void ViewIteratorCallback::end() {}

bool ViewIteratorCallback::descends_into(View*) {
    return true;
}
}
