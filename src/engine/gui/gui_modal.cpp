#include "engine/gui/gui_modal.hpp"

#include "engine/gui/gui_initialization.hpp"
#include "engine/renderer.hpp"
#include "engine/virtual_reality_device.hpp"

namespace engine {

bool process_messages(bool wait) {
    auto* const renderer = Renderer::instance();
    if (renderer == nullptr) {
        return false;
    }
    ++nested_event_loop_depth;
    auto const ended = renderer->process_messages(wait);
    --nested_event_loop_depth;
    return ended;
}

void renderer_pump_messages() {
    auto* const renderer = Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    ++nested_event_loop_depth;
    renderer->discard_mouse_moved_event();
    --nested_event_loop_depth;
}

void renderer_post_close_request() {
    auto* const renderer = Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    renderer->post_close_request();
}

}

namespace engine::gui {

bool modal_loop_renders_frames() {
    if (!head_mounted_gui_storage) {
        return head_mounted_gui_pending_storage;
    }
    auto* const display = head_mounted_display();
    if (display == nullptr) {
        return head_mounted_gui_pending_storage;
    }
    if (!display->active) {
        return true;
    }
    return display->asynchronous == AsynchronousMode::synchronous;
}

}
