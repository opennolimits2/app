#pragma once

#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/job_state.hpp"
#include "engine/renderer.hpp"
#include "engine/virtual_reality_device.hpp"

#include <cstdint>

namespace nolimits {
struct Main;

struct MainWindow : engine::gui::Dialog {
    MainWindow();

    void apply_skin(engine::gui::Skin* applied) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    bool key_event(std::int32_t key, std::int32_t modifiers, std::int32_t down) override;

    Main* main = nullptr;

    void load(engine::JobState& job, Main* owner);
};
}
