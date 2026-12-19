#include "engine/gui/gui.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/window_list_snapshot.hpp"
#include "engine/renderer.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_menu_holder.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/setup_dialog.hpp"

#include <atomic>
#include <cstdint>
#include <vector>

namespace nolimits {

void gui_cancel_active_window() {
    auto snapshot = engine::gui::GuiState::instance()->window_list_snapshot();
    for (auto const& entry : *snapshot.list) {
        auto* const window = entry.get();
        if (!window->requests_repaint) {
            continue;
        }
        engine::gui::Variant const first{};
        engine::gui::Variant const second{};
        window->fire_event(engine::gui::WindowEvent::cancelled, 0, first, second);
    }
}

bool job_reported_messages(engine::JobState const& job) {
    return job.content().has_errors || job.content().has_warnings;
}

void set_gui_application_active(engine::ApplicationActivation active) {
    auto& stored = engine::gui::mutable_application_active;
    if (engine::gui::GuiState::instance() == nullptr || stored == active) {
        return;
    }
    stored = active;
    if (active == engine::ApplicationActivation::miniaturized) {
        engine::gui::set_focus_view(nullptr, engine::gui::FocusReason::pointer);
        return;
    }
    if (active > engine::ApplicationActivation::activated) {
        return;
    }
    if (active == engine::ApplicationActivation::deactivated) {
        engine::gui::set_focus_view(nullptr, engine::gui::FocusReason::pointer);
    }
    auto const snapshot = engine::gui::GuiState::instance()->window_list_snapshot();
    for (auto const& entry : *snapshot.list) {
        if (entry->requests_repaint) {
            entry->invalidate(true, nullptr);
        }
    }
    std::int32_t expected = 0;
    std::atomic_ref{engine::Renderer::pending_frames}.compare_exchange_strong(expected, 1, std::memory_order_relaxed);
}

void* as_default_audio_device_changed_message(void* message) {
    return dynamic_cast<engine::DefaultAudioDeviceChangedMessage*>(static_cast<engine::CustomWindowMessage*>(message));
}

namespace {

template <void (engine::gui::View::*command)()>
void focus_view_command() {
    auto* const view = engine::gui::GuiState::instance()->focus_view.get();
    if (view == nullptr) {
        return;
    }
    (view->*command)();
}

}

void gui_cut() {
    focus_view_command<&engine::gui::View::cut>();
}

void gui_copy() {
    focus_view_command<&engine::gui::View::copy>();
}

void gui_paste() {
    focus_view_command<&engine::gui::View::paste>();
}

void gui_select_all() {
    focus_view_command<&engine::gui::View::select_all>();
}

}
