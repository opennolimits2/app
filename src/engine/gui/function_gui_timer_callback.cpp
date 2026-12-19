#include "engine/gui/function_gui_timer_callback.hpp"

#include "engine/gui/gui_timer_callback.hpp"

#include <cstdint>

namespace engine::gui {
FunctionGuiTimerCallback::FunctionGuiTimerCallback(GuiTimerFunction function) : function(function) {}

void FunctionGuiTimerCallback::fire(std::uint32_t time) {
    function(time);
}
}
