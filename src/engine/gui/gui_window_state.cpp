#include "engine/gui/gui_window.hpp"

#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_view.hpp"

namespace engine::gui {

IntrusivePointer<Window> create_window(WindowStyle const* style) {
    auto requested = *style;
    return IntrusivePointer<Window>{new Window(&requested)};
}

bool enabled_view_accepts_focus(View* view) {
    return view->is_enabled();
}

}
