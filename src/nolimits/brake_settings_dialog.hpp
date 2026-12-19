#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::gui {
struct TextFieldView;
}

namespace nolimits {
struct BrakeSettingsDialog : engine::gui::Dialog {
    BrakeSettingsDialog();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    std::string friction_tire_text;
    std::string linear_motor_text;
    std::string friction_brake_text;
    std::string magnetic_brake_text;
    std::string name;
    std::vector<std::string> other_section_names;
    std::uint32_t brake_mode;
    std::uint32_t brake_type;
    bool transport_enabled;
    std::uint8_t transport_type;
    double transport_speed;
    double transport_acceleration;
    double transport_deceleration;
    double trim_speed;
    double trim_speed_tolerance;
    double brake_deceleration;
    std::uint8_t trigger_train_position;
    double trigger_section_position;
    double wait_time;
    double extra_block_length;
    bool complete_stop;
    bool launch_enabled;
    double launch_acceleration;
    double launch_speed;
    bool has_transfer_table;
    bool transfer_table_mode_is_four;
    bool maintenance_mode;

    void update_controls(bool transport_changed, bool brake_mode_changed, bool launch_changed);

private:
    static void clear_text_field(engine::gui::TextFieldView* view);
};

}
