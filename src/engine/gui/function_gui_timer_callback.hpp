#pragma once

#include "engine/gui/gui_timer_callback.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>

namespace engine::gui {
struct FunctionGuiTimerCallback : GuiTimerCallback {
    explicit FunctionGuiTimerCallback(GuiTimerFunction function);
    void fire(std::uint32_t time) override;

    GuiTimerFunction function = nullptr;
};
}
