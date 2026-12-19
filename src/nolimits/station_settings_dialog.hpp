#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "nolimits/section.hpp"
#include "nolimits/setup_dialog.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::gui {
struct ComboBoxView;
}

namespace nolimits {
struct Park;
struct NLSection;

struct StationSettingsDialog : engine::gui::Dialog {
    explicit StationSettingsDialog(Park* owner);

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
    std::uint32_t brake_type;
    bool transport_enabled;
    std::uint32_t transport_type;
    double transport_speed;
    double transport_acceleration;
    double transport_deceleration;
    double brake_deceleration;
    double dispatch_time_mean;
    double minimum_dispatch_time;
    double maximum_dispatch_time;
    double dispatch_time_deviation;
    double extra_block_length;
    bool launch_enabled;
    double launch_acceleration;
    double launch_speed;
    bool gates_disabled;
    bool maintenance_mode;
    bool shuttle_backwards_start;
    bool right_entrance;
    std::int32_t pass_through_count;
    StationBuildingOption station_display;
    StationControlPanelOption control_panel;
    StationStairs entrance_stairs;
    StationStairs exit_stairs;
    std::int32_t station_index;
    std::vector<std::uint32_t> synchronized_stations;
    std::array<std::uint32_t, 2> station_colors;
    std::uint32_t third_station_color;
    std::string control_panel_object_name;
    Park* park;
    SetupOptionList building_options;
    SetupOptionList gate_options;

    void remove_unavailable_synchronized_stations();
    void refresh_synchronized_list();
    void update_controls(bool transport_changed, bool launch_changed);
    bool collect_other_stations(std::vector<std::string>* names, std::vector<std::uint32_t>* station_ids) const;
    void add_synchronized_station();

private:
    static void fill_stairs_combo(engine::gui::ComboBoxView& combo);
};

void describe_station(NLSection const* section, std::string* text);
}
