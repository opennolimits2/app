#pragma once

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/key_code.hpp"
#include "engine/mouse_button.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "engine/gui/gui_types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <variant>

namespace engine::gui {
struct GUIObject;

using Variant = std::variant<std::monostate, void const*, double, std::int32_t, bool>;

enum class EventType {
    activate_window = 1,
    show_window,
    hide_window,
    close_window,
    release_mouse_capture,
    scroll,
    screen_changed,
    character,
    key,
    mouse_move,
    mouse_button,
    object,
    window,
    timer,
    window_update,
    navigation,
    gesture,
};

enum class WindowEvent {
    update,
    close_requested,
    hidden,
    shown,
    mouse_entered,
    mouse_exited,
    input,
    rect_changed,
    cancelled,
    key,
};

struct EventArguments {
    std::int32_t first = 0;
    std::int32_t second = 0;
};

struct ScrollEventPayload {
    Point point;
    WheelMotion motion;
    float depth = 0;
};

struct KeyEventPayload {
    KeyCode key = KeyCode::none;
    std::int32_t scan_code = 0;
    KeyAction action = KeyAction::released;
};

struct KeyInput {
    KeyCode key = KeyCode::none;
    std::uint8_t scan_code = 0;
    std::int32_t action = 0;
};

struct MouseMoveEventPayload {
    Point point;
    float depth = 0;
};

enum class ButtonAction {
    released,
    pressed,
    double_clicked,
};

struct MouseButtonEventPayload {
    MouseButton button = MouseButton::none;
    ButtonAction state = ButtonAction::released;
    Point point;
    float depth = 0;
};

struct WindowUpdateEventPayload {
    std::int32_t time = 0;
    float delta = 0;
};

struct GestureEventPayload {
    std::int32_t gesture = 0;
    Point point;
    float depth = 0;
    float amount = 0;
};

struct GUIEvent {
    std::int32_t type = 0;
    IntrusivePointer<RefObject> source;
    std::variant<EventArguments, ScrollEventPayload, KeyEventPayload, MouseMoveEventPayload, MouseButtonEventPayload, WindowUpdateEventPayload,
                 GestureEventPayload>
        payload;
    Variant first_parameter;
    Variant second_parameter;

    explicit GUIEvent(std::int32_t event_type);
    GUIEvent(std::int32_t event_type, RefObject* event_source);
    GUIEvent(std::int32_t event_type, RefObject* event_source, std::int32_t first, std::int32_t second);
    GUIEvent(GUIEvent const& other) = default;
    GUIEvent& operator=(GUIEvent const&) = delete;
};

struct ObjectEventData {
    Variant first;
    Variant second;
    std::int32_t argument = 0;
    std::uint8_t type = 0;
};

inline double object_event_number(ObjectEventData const* data) {
    ASSERT(std::holds_alternative<double>(data->first));
    return std::get<double>(data->first);
}

struct PointerInput {
    Point point;
    MouseButton button = MouseButton::none;
    bool pressed = false;
};

void send_object_event(GUIObject* source, std::int32_t type, std::int32_t argument, Variant const& first, Variant const& second);
}
