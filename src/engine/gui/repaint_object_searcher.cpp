#include "engine/gui/repaint_object_searcher.hpp"

#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"

namespace engine::gui {
void RepaintObjectSearcher::visit(GUIObject* object) {
    if (!repaints) {
        return;
    }
    object->repaint();
}

RepaintObjectSearcher::RepaintObjectSearcher(bool repaint) : repaints(repaint) {}
}
