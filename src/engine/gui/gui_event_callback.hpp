#pragma once

#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_general_callback.hpp"
#include "engine/gui/gui_object_event_callback.hpp"
#include "engine/gui/window_event_callback.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>

namespace engine::gui {
struct GUIObject;
struct Window;

template <typename Target>
struct ObjectEventCallbackMemberImpl : GUIObjectEventCallback {
    using Method = bool (Target::*)(GUIObject* source, ObjectEventData const* data);

    ObjectEventCallbackMemberImpl(Target* target, Method method) : method(method), target(target) {}

    bool handle_object_event(GUIObject* source, ObjectEventData const* data) override {
        return (target->*method)(source, data);
    }

    Method method = nullptr;
    Target* target = nullptr;
};

template <typename UserData>
struct ObjectEventCallbackStaticImpl : GUIObjectEventCallback {
    using Function = bool (*)(UserData user_data, GUIObject* source, ObjectEventData const* data);

    ObjectEventCallbackStaticImpl(Function function, UserData user_data) : function(function), user_data(user_data) {}

    bool handle_object_event(GUIObject* source, ObjectEventData const* data) override {
        return function(user_data, source, data);
    }

    Function function = nullptr;
    UserData user_data;
};

template <typename Target>
struct WindowEventCallbackImpl : WindowEventCallback {
    using Method = bool (Target::*)(Window* source, WindowEvent type, std::int32_t argument, Variant const* first, Variant const* second);

    WindowEventCallbackImpl(Target* target, Method method) : method(method), target(target) {}

    bool handle_window_event(Window* source, WindowEvent type, std::int32_t argument, Variant const* first, Variant const* second) override {
        auto const first_copy = *first;
        auto const second_copy = *second;
        return (target->*method)(source, type, argument, &first_copy, &second_copy);
    }

    Method method = nullptr;
    Target* target = nullptr;
};

template <typename Target>
struct MethodFunctionGuiGeneralCallback : GuiGeneralCallback {
    using Method = void (Target::*)();

    MethodFunctionGuiGeneralCallback(Target* target, Method method) : target(target), method(method) {}

    void invoke() override {
        (target->*method)();
    }

    Target* target = nullptr;
    Method method = nullptr;
};

}
