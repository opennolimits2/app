#include "nolimits/brake_settings_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/text_field_view.hpp"
#include "nolimits/g_force_converter.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_name_validation.hpp"
#include "nolimits/unit_system_calls.hpp"

#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

namespace {

constexpr std::int32_t NO_TRANSPORT_CHOICE = -1;

constexpr auto ZERO = 0.0;
constexpr auto MAXIMUM_ACCELERATION = 8.0;
constexpr auto MINIMUM_SPEED = 0.25;
constexpr auto MAXIMUM_SPEED = 70.0;

}

void BrakeSettingsDialog::clear_text_field(engine::gui::TextFieldView* view) {
    view->set_value_type(engine::gui::TextFieldValueType::plain);
    view->set_string_value_checked("");
}

BrakeSettingsDialog::BrakeSettingsDialog() {
    engine::FilePath const layout_path("base:data/gui/editor/track/brakesettings.xml");
    load_path(layout_path, true);
}

void BrakeSettingsDialog::update_controls() {
    friction_brake_text.append("*");
    magnetic_brake_text.append("*");
    friction_tire_text.append("**");
    linear_motor_text.append("**");
    Dialog::update_controls();
    update_controls(false, false, false);
}

void BrakeSettingsDialog::update_controls(bool transport_changed, bool brake_mode_changed, bool launch_changed) {
    auto* const window = this;
    auto const no_transfer_table = !has_transfer_table;
    if (has_transfer_table) {
        window->set_view_enabled("brakemode.radiogroup", false);
    }
    auto extra_block_length_applies = no_transfer_table;
    if (maintenance_mode) {
        window->set_view_enabled("brakemode.radiogroup", false);
        window->set_view_enabled("launch.checkbox", false);
        window->set_view_enabled("launchspeed.textfield", false);
        window->set_view_enabled("launchaccel.textfield", false);
        auto launch_speed_view = window->find_text_field_view("launchspeed.textfield");
        if (launch_speed_view.get() != nullptr) {
            clear_text_field(launch_speed_view.get());
        }
        auto launch_acceleration_view = window->find_text_field_view("launchaccel.textfield");
        launch_speed_view.reset();
        if (launch_acceleration_view.get() != nullptr) {
            clear_text_field(launch_acceleration_view.get());
            launch_acceleration_view.reset();
        }
        extra_block_length_applies = false;
    }
    auto transport_checked = false;
    if (window->get_view_boolean("transport.checkbox", &transport_checked)) {
        if (transport_changed || !transport_checked) {
            window->set_view_integer("transporttype.radiogroup", transport_checked ? 0 : -1);
            window->set_view_numeric("transportspeed.textfield", unit_system().get()->speed_to_unit(20.0 / 9.0));
            auto const default_acceleration = 0.5;
            window->set_view_numeric("transportaccel.textfield", default_acceleration);
            window->set_view_numeric("transportdecel.textfield", default_acceleration);
            window->set_view_boolean("launch.checkbox", false);
        }
        window->set_view_enabled("transporttype.radiogroup", transport_checked);
        window->set_view_enabled("transportspeed.textfield", transport_checked);
        window->set_view_enabled("transportaccel.textfield", transport_checked);
        window->set_view_enabled("transportdecel.textfield", transport_checked);
        if (!maintenance_mode) {
            auto launch_checked = false;
            window->get_view_boolean("launch.checkbox", &launch_checked);
            if (launch_changed || !launch_checked) {
                window->set_view_numeric("launchspeed.textfield", unit_system().get()->speed_to_unit(250.0 / 9.0));
                window->set_view_numeric("launchaccel.textfield", 0.8);
            }
            window->set_view_enabled("launch.checkbox", transport_checked);
            window->set_view_enabled("launchspeed.textfield", transport_checked && launch_checked);
            window->set_view_enabled("launchaccel.textfield", transport_checked && launch_checked);
        }
    }
    std::int32_t brake_mode_choice;
    if (!maintenance_mode && window->get_view_integer("brakemode.radiogroup", &brake_mode_choice)) {
        auto const chosen_brake_mode = static_cast<BrakeMode>(brake_mode_choice);
        if (brake_mode_changed || chosen_brake_mode != BrakeMode::block) {
            window->set_view_boolean("completestop.checkbox", false);
            window->set_view_numeric("waittime.textfield", ZERO);
        }
        auto const block_mode = chosen_brake_mode == BrakeMode::block;
        extra_block_length_applies = block_mode && extra_block_length_applies;
        window->set_view_enabled("completestop.checkbox", block_mode);
        window->set_view_enabled("waittime.textfield", block_mode);
    }
    if (!extra_block_length_applies) {
        window->set_view_numeric("extrablocklength.textfield", ZERO);
    }
    window->set_view_enabled("extrablocklength.textfield", extra_block_length_applies);
}

void BrakeSettingsDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    auto transport_choice = static_cast<std::int32_t>(transport_type);
    if (exchange->direction == DataExchangeDirection::to_controls && !transport_enabled) {
        transport_choice = NO_TRANSPORT_CHOICE;
    }
    if (!maintenance_mode) {
        auto brake_mode_choice = static_cast<std::int32_t>(brake_mode);
        exchange->integer("brakemode.radiogroup", &brake_mode_choice);
        brake_mode = static_cast<std::uint32_t>(brake_mode_choice);
    }
    exchange->set_label_text("brakeatype.radiobutton", friction_brake_text.c_str());
    exchange->set_label_text("brakebtype.radiobutton", magnetic_brake_text.c_str());
    exchange->set_label_text("transportatype.radiobutton", friction_tire_text.c_str());
    exchange->set_label_text("transportbtype.radiobutton", linear_motor_text.c_str());
    exchange->string("name.textfield", &name, true);
    exchange->validate_with_callback("name.textfield", &validate_unique_section_name, &other_section_names);
    auto brake_type_choice = static_cast<std::int32_t>(brake_type);
    exchange->integer("braketype.radiogroup", &brake_type_choice);
    brake_type = static_cast<std::uint32_t>(brake_type_choice);
    exchange->check_box("transport.checkbox", &transport_enabled);
    exchange->integer("transporttype.radiogroup", &transport_choice);
    auto* const units = unit_system().get();
    auto* const acceleration_converter = &GForceConverter::instance();
    exchange->converted_double("brakedecel.textfield", &brake_deceleration, acceleration_converter);
    exchange->validate_number_range_effect("brakedecel.textfield", ZERO, MAXIMUM_ACCELERATION);
    exchange->converted_double("speedlimit.textfield", &trim_speed, units->speed_converter());
    auto minimum_speed_in_unit = units->speed_to_unit(MINIMUM_SPEED);
    auto maximum_speed_in_unit = units->speed_to_unit(MAXIMUM_SPEED);
    exchange->validate_number_range_effect("speedlimit.textfield", minimum_speed_in_unit, maximum_speed_in_unit);
    exchange->set_label_text("speedlimitunit.label", units->speed_unit_name());
    exchange->converted_double("extrablocklength.textfield", &extra_block_length, units->distance_converter());
    exchange->validate_number_minimum_effect("extrablocklength.textfield", ZERO);
    exchange->set_label_text("extrablocklengthunit.label", units->length_unit_name());
    exchange->converted_double("hysteresis.textfield", &trim_speed_tolerance, units->speed_converter());
    minimum_speed_in_unit = units->speed_to_unit(MINIMUM_SPEED);
    maximum_speed_in_unit = units->speed_to_unit(MAXIMUM_SPEED);
    exchange->validate_number_range_effect("hysteresis.textfield", minimum_speed_in_unit, maximum_speed_in_unit);
    exchange->set_label_text("hysteresisunit.label", units->speed_unit_name());
    exchange->double_value("waittime.textfield", &wait_time);
    exchange->validate_number_range_effect("waittime.textfield", ZERO, 1000.0);
    exchange->check_box("completestop.checkbox", &complete_stop);
    auto trigger_train_choice = static_cast<std::int32_t>(static_cast<std::int8_t>(trigger_train_position));
    exchange->integer("triggertrainpos.radiogroup", &trigger_train_choice);
    trigger_train_position = static_cast<std::uint8_t>(trigger_train_choice);
    exchange->double_value("triggersectionpos.slider", &trigger_section_position);
    exchange->set_label_text("transportspeedunit.label", units->speed_unit_name());
    exchange->converted_double("transportspeed.textfield", &transport_speed, units->speed_converter());
    minimum_speed_in_unit = units->speed_to_unit(MINIMUM_SPEED);
    maximum_speed_in_unit = units->speed_to_unit(MAXIMUM_SPEED);
    exchange->validate_number_range_effect("transportspeed.textfield", minimum_speed_in_unit, maximum_speed_in_unit);
    exchange->converted_double("transportaccel.textfield", &transport_acceleration, acceleration_converter);
    exchange->validate_number_range_effect("transportaccel.textfield", ZERO, MAXIMUM_ACCELERATION);
    exchange->converted_double("transportdecel.textfield", &transport_deceleration, acceleration_converter);
    exchange->validate_number_range_effect("transportdecel.textfield", ZERO, MAXIMUM_ACCELERATION);
    exchange->set_label_text("launchspeedunit.label", units->speed_unit_name());
    if (!maintenance_mode) {
        exchange->check_box("launch.checkbox", &launch_enabled);
        exchange->converted_double("launchspeed.textfield", &launch_speed, units->speed_converter());
        minimum_speed_in_unit = units->speed_to_unit(MINIMUM_SPEED);
        maximum_speed_in_unit = units->speed_to_unit(MAXIMUM_SPEED);
        exchange->validate_number_range_effect("launchspeed.textfield", minimum_speed_in_unit, maximum_speed_in_unit);
        exchange->converted_double("launchaccel.textfield", &launch_acceleration, acceleration_converter);
        exchange->validate_number_range_effect("launchaccel.textfield", 0.01, MAXIMUM_ACCELERATION);
    }
    if (exchange->direction == DataExchangeDirection::from_controls) {
        if (transport_choice == NO_TRANSPORT_CHOICE) {
            transport_choice = 0;
        }
        transport_type = static_cast<std::uint8_t>(transport_choice);
    }
}

bool BrakeSettingsDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) {
    auto* const window = this;
    if (event->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        if (!source->has_identifier("centertrigger.button")) {
            return false;
        }
        window->set_view_integer("triggertrainpos.radiogroup", 1);
        window->set_view_numeric("triggersectionpos.slider", 0.5);
        return true;
    }
    if (event->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::integer_value_changed)) {
        if (!source->has_identifier("brakemode.radiogroup")) {
            return false;
        }
        update_controls(false, true, false);
        return true;
    }
    if (event->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        return false;
    }
    if (source->has_identifier("transport.checkbox")) {
        update_controls(true, false, false);
        return true;
    }
    if (!source->has_identifier("launch.checkbox")) {
        return false;
    }
    update_controls(false, false, true);
    return true;
}

void BrakeSettingsDialog::help_requested() {
    HelpBrowser::open_page("pages/brakesettings.html");
}

}
