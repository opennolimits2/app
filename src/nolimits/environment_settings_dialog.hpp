#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_dialog.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::gui {
struct DataExchange;
struct GUIObject;
struct ObjectEventData;
}

namespace nolimits {
struct MultiBrowserDialog;

struct EnvironmentSettingsDialog : engine::gui::Dialog {
    EnvironmentSettingsDialog();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    engine::FilePath environment_path;
    bool override_date = false;
    std::array<std::uint8_t, 4> date = {1, 1, 0, 0};
    bool override_weather = false;
    float rain = 0;
    float snow = 0;
    float wind = 0;
    float fog = 0;
    float cloud = 0;
    float overcast = 0;
    float thunder = 0;
    bool controls_ready = false;

    void update_control_states();
    void browse_environment_file();

private:
    void clamp_text_field(char const* identifier, bool enabled, std::int32_t lowest, std::int32_t highest);
};

MultiBrowserDialog* open_environment_browser(bool library_enabled, char const* category, engine::FilePath const& base, bool select_base);
}
