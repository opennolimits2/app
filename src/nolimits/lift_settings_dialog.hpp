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
struct LiftSettingsDialog : engine::gui::Dialog {
    LiftSettingsDialog();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    std::string tire_drive_text;
    std::string name;
    std::vector<std::string> other_section_names;
    double speed;
    double acceleration;
    double deceleration;
    double extra_block_length;
    std::int32_t lift_type;
    std::int32_t motor_type;
    bool anti_rollback;
    bool dive_coaster_mode;
    bool silent_lift;
    bool no_block;
    bool shuttle_gentle_second_pass;
    bool shuttle_mode;
    bool controls_ready = false;

    void update_control_states();
};

}
