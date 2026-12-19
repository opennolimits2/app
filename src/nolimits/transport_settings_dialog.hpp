#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
enum class TransportType;

struct TransportSettingsDialog : engine::gui::Dialog {
    TransportSettingsDialog();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    std::string friction_tire_text;
    std::string linear_motor_text;
    double speed;
    double acceleration;
    double deceleration;
    TransportType transport_type;
    std::string name;
    std::vector<std::string> other_section_names;
    double shuttle_speeding_down_minimum_speed;
    std::int32_t shuttle_speeding_up_passes;
    bool shuttle_mode;
    bool shuttle_speeding_down;

    void update_control_states();
};

}
