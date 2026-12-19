#include "engine/gui/base_id_object_searcher.hpp"

#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_object_iterator_callback.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {
BaseIdObjectSearcher::BaseIdObjectSearcher(char const* searched_identifier) : identifier(searched_identifier) {}

BaseIdObjectSearcher::~BaseIdObjectSearcher() = default;

void BaseIdObjectSearcher::visit(GUIObject* object) {
    if (found_object != nullptr) {
        return;
    }
    if (object->identifier != identifier) {
        return;
    }
    found_object = IntrusivePointer<GUIObject>::retained(object);
    continues = false;
}
}
