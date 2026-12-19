#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "nolimits/background_generator.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/environment_river.hpp"

#include <array>
#include <cstdint>
#include <span>

namespace nolimits {
struct EnvironmentRiverGeneratorDialog : engine::gui::Dialog {
    explicit EnvironmentRiverGeneratorDialog(Environment* edited);
    ~EnvironmentRiverGeneratorDialog() override;

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    BackgroundGenerator generator;
    Environment* environment = nullptr;
    std::array<EnvironmentRiver, 3> rivers;
    std::array<bool, 3> river_enabled = {};
    bool update_enabled = false;

    void update_enabled_states();
    void update_preview();
    void draw_height_preview(char const* canvas_identifier);
};
}
