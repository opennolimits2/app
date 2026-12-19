#include "nolimits/station_settings_dialog.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/gui/pop_up_menu.hpp"
#include "engine/gui/pop_up_menu_callback.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/g_force_converter.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/park.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_name_validation.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {

constexpr std::int32_t NO_TRANSPORT_CHOICE = -1;

constexpr auto ZERO = 0.0;
constexpr auto MAXIMUM_WAIT_TIME = 1000.0;
constexpr auto MAXIMUM_ACCELERATION = 8.0;
constexpr auto MINIMUM_SPEED = 0.25;
constexpr auto MAXIMUM_SPEED = 70.0;
}

void StationSettingsDialog::fill_stairs_combo(engine::gui::ComboBoxView& combo) {
    combo.clear_items(false);
    combo.add_item("None", false);
    combo.add_item("Begin/Front", false);
    combo.add_item("Begin/Side", false);
    combo.add_item("End/Front", false);
    combo.add_item("End/Side", false);
    combo.refresh_items();
}

void describe_station(NLSection const* section, std::string* text) {
    auto const* const coaster = section->coaster;
    if (coaster == nullptr) {
        text->clear();
        return;
    }
    text->assign(section->section_settings()->name());
    engine::trim(*text);
    if (text->empty()) {
        text->assign("Unnamed Station");
    }
    text->append(" (");
    text->append(coaster->name());
    text->append(")");
}

StationSettingsDialog::StationSettingsDialog(Park* owner) : park(owner) {
    engine::FilePath const layout_path("base:data/gui/editor/track/stationsettings.xml");
    load_path(layout_path, true);
    add_option(building_options.options, "Full Building", static_cast<std::uint8_t>(StationBuildingOption::full_building), true);
    add_option(building_options.options, "No Roof", static_cast<std::uint8_t>(StationBuildingOption::no_roof), false);
    add_option(building_options.options, "With Gates", static_cast<std::uint8_t>(StationBuildingOption::with_gates), false);
    add_option(building_options.options, "With Special Platform", static_cast<std::uint8_t>(StationBuildingOption::with_special_platform), false);
    add_option(building_options.options, "Hide All", static_cast<std::uint8_t>(StationBuildingOption::hide_all), false);
    add_option(gate_options.options, "Off", static_cast<std::uint8_t>(StationControlPanelOption::off), true);
    add_option(gate_options.options, "Automatic (when Floor)", static_cast<std::uint8_t>(StationControlPanelOption::automatic), false);
    add_option(gate_options.options, "At Scene Object Location", static_cast<std::uint8_t>(StationControlPanelOption::at_scene_object_location), false);
}

void StationSettingsDialog::update_controls() {
    auto* const window = this;
    friction_brake_text.append("*");
    magnetic_brake_text.append("*");
    friction_tire_text.append("**");
    linear_motor_text.append("**");
    auto view = window->find_text_field_view("passes.textfield");
    if (view.get() != nullptr) {
        view->set_integer_range(0, 0xff);
    }
    view = window->find_text_field_view("deviationwaittime.textfield");
    if (view.get() != nullptr) {
        view->set_number_range(ZERO, MAXIMUM_WAIT_TIME);
    }
    auto combo = window->find_combo_box_view("display.combobox");
    if (combo.get() != nullptr) {
        combo->clear_items(false);
        for (auto const& option : building_options.options) {
            combo->add_item(option.name.c_str(), false);
        }
        combo->refresh_items();
    }
    combo = window->find_combo_box_view("controlpanel.combobox");
    if (combo.get() != nullptr) {
        combo->clear_items(false);
        for (auto const& option : gate_options.options) {
            combo->add_item(option.name.c_str(), false);
        }
        combo->refresh_items();
    }
    combo = window->find_combo_box_view("entrancestairs.combobox");
    if (combo.get() != nullptr) {
        fill_stairs_combo(*combo.get());
    }
    combo = window->find_combo_box_view("exitstairs.combobox");
    if (combo.get() != nullptr) {
        fill_stairs_combo(*combo.get());
    }
    Dialog::update_controls();
    remove_unavailable_synchronized_stations();
    refresh_synchronized_list();
    update_controls(false, false);
}

void StationSettingsDialog::remove_unavailable_synchronized_stations() {
    auto previous = std::move(synchronized_stations);
    std::vector<std::uint32_t> available;
    collect_other_stations(nullptr, &available);
    for (std::size_t remaining = previous.size(); remaining != 0; --remaining) {
        auto const station = previous[remaining - 1];
        auto found = false;
        for (auto const candidate : available) {
            if (candidate == station) {
                found = true;
                break;
            }
        }
        if (!found) {
            previous.erase(previous.begin() + static_cast<std::ptrdiff_t>(remaining - 1));
        }
    }
    synchronized_stations = std::move(previous);
}

void StationSettingsDialog::refresh_synchronized_list() {
    std::string label;
    auto list = find_list_view("sync.list");
    if (list.get() == nullptr) {
        return;
    }
    list->clear_items(false);
    for (auto const station : synchronized_stations) {
        auto* const section = park->find_station_section(static_cast<std::int32_t>(station));
        if (section == nullptr) {
            continue;
        }
        if (section->settings.type != SectionType::station) {
            continue;
        }
        describe_station(section, &label);
        list->add_text_item(label.c_str(), false);
    }
    list->layout();
}

void StationSettingsDialog::update_controls(bool transport_changed, bool launch_changed) {
    auto* const window = this;
    auto unloading_only = false;
    auto transport = false;
    if (window->get_view_boolean("transport.checkbox", &transport)) {
        if (transport_changed || !transport) {
            window->set_view_integer("transporttype.radiogroup", transport ? 0 : -1);
            window->set_view_numeric("transportspeed.textfield", unit_system().get()->speed_to_unit(20.0 / 9.0));
            auto const acceleration = 0.5;
            window->set_view_numeric("transportaccel.textfield", acceleration);
            window->set_view_numeric("transportdecel.textfield", acceleration);
        }
        window->set_view_enabled("transporttype.radiogroup", transport);
        window->set_view_enabled("transportspeed.textfield", transport);
        window->set_view_enabled("transportaccel.textfield", transport);
        window->set_view_enabled("transportdecel.textfield", transport);
        auto launch = false;
        if (window->get_view_boolean("launch.checkbox", &launch)) {
            if (launch_changed || !launch) {
                window->set_view_numeric("launchspeed.textfield", unit_system().get()->speed_to_unit(250.0 / 9.0));
                window->set_view_numeric("launchaccel.textfield", 0.8);
            }
            window->set_view_enabled("launch.checkbox", transport);
            window->set_view_enabled("launchspeed.textfield", transport && launch);
            window->set_view_enabled("launchaccel.textfield", transport && launch);
        }
    }
    auto const maintenance = maintenance_mode;
    if (!maintenance) {
        window->set_view_enabled("shuttlebackwardsstart.checkbox", false);
    }
    auto others_available = false;
    for (auto const& coaster : park->coasters) {
        for (auto const& station : coaster->stations) {
            auto const station_id = station.section->station_id.value;
            if (station_id == station_index) {
                continue;
            }
            auto listed = false;
            for (auto const synchronized : synchronized_stations) {
                if (synchronized == static_cast<std::uint32_t>(station_id)) {
                    listed = true;
                    break;
                }
            }
            if (!listed) {
                others_available = true;
            }
        }
    }
    window->set_view_enabled("addsync.button", others_available);
    std::int32_t selected = -1;
    window->get_view_integer("sync.list", &selected);
    window->set_view_enabled("removesync.button", selected != -1);
    if (window->get_view_boolean("unloadingonly.checkbox", &unloading_only)) {
        window->set_view_text("leftentrance.radiobutton", unloading_only ? "Right Exit" : "Left Entrance");
        window->set_view_text("rightentrance.radiobutton", unloading_only ? "Left Exit" : "Right Entrance");
    }
    auto combo = window->find_combo_box_view("controlpanel.combobox");
    if (combo.get() != nullptr) {
        auto const choice = combo->integer_value();
        auto scene_object_location = false;
        if (static_cast<StationControlPanelOption>(gate_options.value_at(choice)) == StationControlPanelOption::at_scene_object_location) {
            if (!window->is_view_enabled("controlpanelsceneobjectname.textfield")) {
                std::string text;
                window->get_view_string("controlpanelsceneobjectname.textfield", &text);
                if (text.empty()) {
                    window->set_view_string("controlpanelsceneobjectname.textfield", "control_panel");
                }
            }
            scene_object_location = true;
        }
        window->set_view_enabled("controlpanelsceneobjectname.textfield", scene_object_location);
        if (!scene_object_location) {
            window->set_view_string("controlpanelsceneobjectname.textfield", "");
        }
    }
    if (maintenance != 0) {
        window->set_view_numeric("extrablocklength.textfield", ZERO);
    }
    window->set_view_enabled("extrablocklength.textfield", !maintenance);
}

bool StationSettingsDialog::collect_other_stations(std::vector<std::string>* names, std::vector<std::uint32_t>* station_ids) const {
    auto collected = false;
    std::string text;
    for (auto const& coaster : park->coasters) {
        for (auto const& station : coaster->stations) {
            auto* const section = station.section;
            auto const station_id = static_cast<std::uint32_t>(section->station_id.value);
            if (static_cast<std::int32_t>(station_id) == this->station_index) {
                continue;
            }
            auto listed = false;
            for (auto const synchronized : synchronized_stations) {
                if (synchronized == station_id) {
                    listed = true;
                    break;
                }
            }
            if (listed) {
                continue;
            }
            if (names != nullptr) {
                describe_station(section, &text);
                names->push_back(text);
            }
            if (station_ids != nullptr) {
                station_ids->push_back(station_id);
            }
            collected = true;
        }
    }
    return collected;
}

void StationSettingsDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    if (exchange->direction == DataExchangeDirection::to_controls && !transport_enabled) {
        transport_type = static_cast<std::uint32_t>(NO_TRANSPORT_CHOICE);
    }
    if (maintenance_mode) {
        exchange->check_box("shuttlebackwardsstart.checkbox", &shuttle_backwards_start);
    }
    exchange->set_label_text("brakeatype.radiobutton", friction_brake_text.c_str());
    exchange->set_label_text("brakebtype.radiobutton", magnetic_brake_text.c_str());
    exchange->set_label_text("transportatype.radiobutton", friction_tire_text.c_str());
    exchange->set_label_text("transportbtype.radiobutton", linear_motor_text.c_str());
    exchange->string("name.textfield", &name, true);
    exchange->validate_with_callback("name.textfield", &validate_unique_section_name, &other_section_names);
    exchange->double_value("averagewaittime.textfield", &dispatch_time_mean);
    exchange->validate_number_range_effect("averagewaittime.textfield", ZERO, MAXIMUM_WAIT_TIME);
    exchange->double_value("minimumwaittime.textfield", &minimum_dispatch_time);
    exchange->validate_number_range_effect("minimumwaittime.textfield", ZERO, MAXIMUM_WAIT_TIME);
    exchange->double_value("maximumwaittime.textfield", &maximum_dispatch_time);
    exchange->validate_number_range_effect("maximumwaittime.textfield", ZERO, MAXIMUM_WAIT_TIME);
    exchange->double_value("deviationwaittime.textfield", &dispatch_time_deviation);
    exchange->validate_number_range_effect("deviationwaittime.textfield", ZERO, MAXIMUM_WAIT_TIME);
    auto brake_type_choice = static_cast<std::int32_t>(brake_type);
    exchange->integer("braketype.radiogroup", &brake_type_choice);
    brake_type = static_cast<std::uint32_t>(brake_type_choice);
    exchange->check_box("transport.checkbox", &transport_enabled);
    auto transport_type_choice = static_cast<std::int32_t>(transport_type);
    exchange->integer("transporttype.radiogroup", &transport_type_choice);
    transport_type = static_cast<std::uint32_t>(transport_type_choice);
    auto* const acceleration_converter = &GForceConverter::instance();
    exchange->converted_double("brakedecel.textfield", &brake_deceleration, acceleration_converter);
    exchange->validate_number_range_effect("brakedecel.textfield", ZERO, MAXIMUM_ACCELERATION);
    exchange->set_label_text("transportspeedunit.label", unit_system().get()->speed_unit_name());
    exchange->converted_double("transportspeed.textfield", &transport_speed, unit_system().get()->speed_converter());
    auto const minimum_transport_speed = unit_system().get()->speed_to_unit(MINIMUM_SPEED);
    auto const maximum_transport_speed = unit_system().get()->speed_to_unit(MAXIMUM_SPEED);
    exchange->validate_number_range_effect("transportspeed.textfield", minimum_transport_speed, maximum_transport_speed);
    exchange->converted_double("transportaccel.textfield", &transport_acceleration, acceleration_converter);
    exchange->validate_number_range_effect("transportaccel.textfield", ZERO, MAXIMUM_ACCELERATION);
    exchange->converted_double("transportdecel.textfield", &transport_deceleration, acceleration_converter);
    exchange->validate_number_range_effect("transportdecel.textfield", ZERO, MAXIMUM_ACCELERATION);
    exchange->converted_double("extrablocklength.textfield", &extra_block_length, unit_system().get()->distance_converter());
    exchange->validate_number_minimum_effect("extrablocklength.textfield", ZERO);
    exchange->set_label_text("extrablocklengthunit.label", unit_system().get()->length_unit_name());
    exchange->check_box("launch.checkbox", &launch_enabled);
    exchange->set_label_text("launchspeedunit.label", unit_system().get()->speed_unit_name());
    exchange->converted_double("launchspeed.textfield", &launch_speed, unit_system().get()->speed_converter());
    auto const minimum_launch_speed = unit_system().get()->speed_to_unit(MINIMUM_SPEED);
    auto const maximum_launch_speed = unit_system().get()->speed_to_unit(MAXIMUM_SPEED);
    exchange->validate_number_range_effect("launchspeed.textfield", minimum_launch_speed, maximum_launch_speed);
    exchange->converted_double("launchaccel.textfield", &launch_acceleration, acceleration_converter);
    exchange->validate_number_range_effect("launchaccel.textfield", 0.01, MAXIMUM_ACCELERATION);
    auto entrance_choice = static_cast<std::int32_t>(right_entrance);
    exchange->integer("entrance.radiogroup", &entrance_choice);
    right_entrance = entrance_choice == 1;
    exchange->check_box("unloadingonly.checkbox", &gates_disabled);
    exchange->integer("passes.textfield", &pass_through_count);
    exchange->validate_integer_range_effect("passes.textfield", 0, 0xff, false);
    auto display_choice = building_options.index_from_value(building_options.mapped_value(static_cast<std::uint8_t>(station_display)));
    exchange->integer("display.combobox", &display_choice);
    station_display = static_cast<StationBuildingOption>(building_options.value_at(display_choice));
    auto control_panel_choice = gate_options.index_from_value(gate_options.mapped_value(static_cast<std::uint8_t>(control_panel)));
    exchange->integer("controlpanel.combobox", &control_panel_choice);
    control_panel = static_cast<StationControlPanelOption>(gate_options.value_at(control_panel_choice));
    exchange->string("controlpanelsceneobjectname.textfield", &control_panel_object_name, true);
    std::int32_t chosen_gate = -1;
    get_view_integer("controlpanel.combobox", &chosen_gate);
    if (static_cast<StationControlPanelOption>(gate_options.value_at(chosen_gate)) == StationControlPanelOption::at_scene_object_location) {
        exchange->validate_string_length_effect("controlpanelsceneobjectname.textfield", 1, true);
    }
    auto entrance_stairs_choice = static_cast<std::int32_t>(entrance_stairs);
    exchange->integer("entrancestairs.combobox", &entrance_stairs_choice);
    entrance_stairs = static_cast<StationStairs>(entrance_stairs_choice);
    auto exit_stairs_choice = static_cast<std::int32_t>(exit_stairs);
    exchange->integer("exitstairs.combobox", &exit_stairs_choice);
    exit_stairs = static_cast<StationStairs>(exit_stairs_choice);
    exchange->color("structure.color", &station_colors[0]);
    exchange->color("railings.color", &station_colors[1]);
    exchange->color("gates.color", &third_station_color);
    if (exchange->direction == DataExchangeDirection::from_controls && static_cast<std::int32_t>(transport_type) == NO_TRANSPORT_CHOICE) {
        transport_type = 0;
    }
}

void StationSettingsDialog::help_requested() {
    HelpBrowser::open_page("pages/stationsettings.html");
}

bool StationSettingsDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) {
    switch (static_cast<engine::gui::ViewEvent>(event->type)) {
    case engine::gui::ViewEvent::pressed:
        if (source->has_identifier("addsync.button")) {
            add_synchronized_station();
            return true;
        }
        if (!source->has_identifier("removesync.button")) {
            return false;
        }
        {
            std::int32_t selected = -1;
            get_view_integer("sync.list", &selected);
            if (selected < 0 || static_cast<std::size_t>(selected) >= synchronized_stations.size()) {
                return true;
            }
            synchronized_stations.erase(synchronized_stations.begin() + selected);
            refresh_synchronized_list();
        }
        update_controls(false, false);
        return true;
    case engine::gui::ViewEvent::boolean_value_changed:
        if (source->has_identifier("transport.checkbox")) {
            update_controls(true, false);
            return true;
        }
        if (source->has_identifier("launch.checkbox")) {
            update_controls(false, true);
            return true;
        }
        if (!source->has_identifier("unloadingonly.checkbox")) {
            return false;
        }
        update_controls(false, false);
        return true;
    case engine::gui::ViewEvent::integer_value_changed:
        if (!source->has_identifier("controlpanel.combobox")) {
            return false;
        }
        update_controls(false, false);
        return true;
    case engine::gui::ViewEvent::selection_changed:
        if (!source->has_identifier("sync.list")) {
            return false;
        }
        update_controls(false, false);
        return true;
    default:
        return false;
    }
}

void StationSettingsDialog::add_synchronized_station() {
    std::vector<std::string> names;
    std::vector<std::uint32_t> station_ids;
    if (!collect_other_stations(&names, &station_ids)) {
        return;
    }
    auto menu = engine::gui::create_menu_item_menu();
    ASSERT(names.size() == station_ids.size());
    for (auto const& station_name : names) {
        menu->add_text_item(station_name.c_str());
    }
    engine::gui::PopUpMenu pop_up(menu.get(), nullptr, {.focused = true});
    auto const selected = pop_up.show(0, nullptr);
    if (selected != -1) {
        synchronized_stations.push_back(station_ids[static_cast<std::size_t>(static_cast<std::int64_t>(selected))]);
    }
    refresh_synchronized_list();
    update_controls(false, false);
}
}
