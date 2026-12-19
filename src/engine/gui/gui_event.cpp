#include "engine/gui/gui_event.hpp"

#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_state.hpp"

#include <cstdint>

namespace engine::gui {

GUIEvent::GUIEvent(std::int32_t event_type) : type(event_type) {
}

GUIEvent::GUIEvent(std::int32_t event_type, RefObject* event_source) : type(event_type), source(IntrusivePointer<RefObject>::retained(event_source)) {
}

GUIEvent::GUIEvent(std::int32_t event_type, RefObject* event_source, std::int32_t first, std::int32_t second)
    : type(event_type), source(IntrusivePointer<RefObject>::retained(event_source)), payload(EventArguments{.first = first, .second = second}) {
}

void send_object_event(GUIObject* source, std::int32_t type, std::int32_t argument, Variant const& first, Variant const& second) {
    if (GuiState::instance() == nullptr) {
        return;
    }
    GUIEvent event(static_cast<std::int32_t>(EventType::object), source);
    event.payload = EventArguments{.first = type, .second = argument};
    event.first_parameter = first;
    event.second_parameter = second;
    GuiState::instance()->send_event(event);
}

}
