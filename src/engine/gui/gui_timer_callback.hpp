#pragma once

#include "engine/ref_object.hpp"

#include <cstdint>

namespace engine::gui {

using GuiTimerFunction = void (*)(std::uint32_t time);

struct GuiTimerCallback : RefObject {
    virtual void fire(std::uint32_t time) = 0;
};

template <typename Target>
struct MethodFunctionGuiTimerCallback : GuiTimerCallback {
    MethodFunctionGuiTimerCallback(Target* target, void (Target::*method)(std::uint32_t time)) : target(target), method(method) {}

    void fire(std::uint32_t time) override {
        (target->*method)(time);
    }

    Target* target = nullptr;
    void (Target::*method)(std::uint32_t time) = nullptr;
};

}
