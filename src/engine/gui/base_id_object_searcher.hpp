#pragma once

#include "engine/gui/gui_object_iterator_callback.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {
struct GUIObject;

struct BaseIdObjectSearcher : GUIObjectIteratorCallback {
    explicit BaseIdObjectSearcher(char const* searched_identifier);
    ~BaseIdObjectSearcher() override;

    IntrusivePointer<GUIObject> found_object;
    char const* identifier = nullptr;

    void visit(GUIObject* object) override;
};
}
