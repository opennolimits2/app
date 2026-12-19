#include "nolimits/frame_services.hpp"
#include "engine/renderer.hpp"

#include "engine/gui/gui_console_alert.hpp"
#include "engine/gui/gui_console_window.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "engine/main_view.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/user_interface.hpp"

#include <atomic>
#include <cstdint>

namespace nolimits {
engine::gui::ConsoleAlert status_window_new_messages(engine::gui::Window* window) {
    if (window->shown && !window->fading_out) {
        return engine::gui::ConsoleAlert{};
    }
    auto* const console = static_cast<engine::gui::GuiConsoleWindow*>(window);
    auto const alerts = static_cast<engine::gui::ConsoleAlert>(std::atomic_ref{console->alert_flags}.exchange(0, std::memory_order_acq_rel));
    if (has_flag(alerts, engine::gui::ConsoleAlert::error)) {
        return engine::gui::ConsoleAlert::error;
    }
    return alerts & engine::gui::ConsoleAlert::warning;
}

void submit_head_mounted_frame(engine::VirtualRealityDevice* display) {
    if (display->active && display->asynchronous != engine::AsynchronousMode::synchronous) {
        return;
    }
    display->end_frame();
}

bool begin_head_mounted_frame(engine::VirtualRealityDevice* display) {
    if (display->active && display->asynchronous != engine::AsynchronousMode::synchronous) {
        return false;
    }
    return display->begin_frame();
}

void finish_head_mounted_frame() {
    if (!head_mounted_frame_pending) {
        return;
    }
    head_mounted_frame_pending = false;
    if (head_mounted_frame_asynchronous()) {
        head_mounted_frame_asynchronous() = false;
        return;
    }
    if (!head_mounted_frame_begun()) {
        return;
    }
    head_mounted_frame_begun() = false;
    if (auto* display = engine::head_mounted_display(); display != nullptr) {
        submit_head_mounted_frame(display);
    }
}

bool& head_mounted_frame_asynchronous() {
    static bool enabled = false;
    return enabled;
}

bool& head_mounted_frame_begun() {
    static bool enabled = false;
    return enabled;
}
}
