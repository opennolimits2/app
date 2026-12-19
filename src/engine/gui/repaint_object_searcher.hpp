#pragma once

#include "engine/gui/gui_object_iterator_callback.hpp"

namespace engine::gui {
struct GUIObject;

struct RepaintObjectSearcher : GUIObjectIteratorCallback {
    explicit RepaintObjectSearcher(bool repaint);

    bool repaints = false;

    void visit(GUIObject* object) override;
};
}
