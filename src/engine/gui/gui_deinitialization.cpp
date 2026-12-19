#include "engine/gui/gui_initialization.hpp"

#include "engine/bitmap.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_batch_registry.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/window_focus_state.hpp"
#include "engine/gui/window_shadow.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer.hpp"

#include <vector>

namespace engine::gui {

void deinitialize(JobState& job) {
    if (GuiState::instance() == nullptr) {
        return;
    }
    log_verbose("Deinit user interface\n");
    auto* const state = GuiState::instance();
    state->head_mounted.reset();
    for (auto& cursor_image : state->cursor_images) {
        cursor_image.image.reset();
    }
    Renderer::instance()->set_cursor(nullptr);
    state->locked_cursor.reset();
    tracked_view_generation() = 0;
    for (auto& cursor : state->system_cursors) {
        cursor.reset();
    }
    state->focus_view.reset();
    state->mouse_over_view.reset();
    if (state->timer != nullptr) {
        state->timer->stop();
        state->timer.reset();
    }
    state->tooltip_view.reset();
    if (tooltip_state().phase == TooltipPhase::shown && state->tooltip_window.get() != nullptr) {
        state->tooltip_window->send_hide_event();
    }
    state->tooltip_window.reset();
    tooltip_state().phase = TooltipPhase::idle;
    state->window_list_pool.clear();
    WindowList retained_windows = state->windows;
    state->windows.clear();
    retained_windows.clear();
    for (auto& captured : state->captured_windows) {
        captured.reset();
    }
    state->window_shadows.clear();
    state->skin.reset();
    state->graphics.reset();
    state->renderer.reset();
    state->released_textures.clear();
    state->font_cache.clear();
    state->animation_clients.clear();
    timers_changed_storage = true;
    state->deferred_calls.clear();
    state->repaint_listeners.clear();
    repaint_listeners_stopped = true;
    mutable_application_active = ApplicationActivation::deactivated;
    state->batch_registry.reset();
    if (!gui_parameters().settings_path.text.empty()) {
        state->recent_data.save(job, gui_parameters().settings_path);
    }
    GuiState::owned_instance().reset();
    GuiState::instance() = nullptr;
}

}
