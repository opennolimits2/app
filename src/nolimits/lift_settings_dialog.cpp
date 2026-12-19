#include "nolimits/lift_settings_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/g_force_converter.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/section_name_validation.hpp"
#include "nolimits/unit_system_calls.hpp"

#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

LiftSettingsDialog::LiftSettingsDialog() {
    engine::FilePath const layout_path("base:data/gui/editor/track/liftsettings.xml");
    load_path(layout_path, true);
}

void LiftSettingsDialog::update_controls() {
    tire_drive_text.append("*");
    Dialog::update_controls();
    controls_ready = true;
    update_control_states();
}

void LiftSettingsDialog::update_control_states() {
    auto* const window = this;
    auto dive_coaster = false;
    if (!controls_ready) {
        return;
    }
    window->get_view_boolean("divecoastermode.checkbox", &dive_coaster);
    auto const dive_coaster_active = !shuttle_mode && dive_coaster;
    window->set_view_enabled("antirollback.checkbox", !shuttle_mode);
    window->set_view_enabled("divecoastermode.checkbox", !shuttle_mode);
    window->set_view_enabled("shuttlegentlesecondpass.checkbox", shuttle_mode);
    window->set_view_enabled("noblock.checkbox", !shuttle_mode);
    auto const manual_values = !dive_coaster_active;
    window->set_view_enabled("speed.textfield", manual_values);
    window->set_view_enabled("decel.textfield", manual_values);
    window->set_view_enabled("accel.textfield", manual_values);
    auto no_block_checked = false;
    bool extra_block_length_enabled = false;
    if (!shuttle_mode) {
        window->get_view_boolean("noblock.checkbox", &no_block_checked);
        extra_block_length_enabled = !no_block_checked;
    } else {
        window->set_view_boolean("noblock.checkbox", false);
    }
    if (dive_coaster_active) {
        auto* const units = unit_system().get();
        window->set_view_numeric("speed.textfield", units->speed_to_unit(0x1.aaaaaaaaaaaaap0));
        window->set_view_numeric("accel.textfield", 0.5);
        window->set_view_numeric("decel.textfield", 0.1);
    }
    if (!extra_block_length_enabled) {
        window->set_view_numeric("extrablocklength.textfield", 0.0);
    }
    window->set_view_enabled("extrablocklength.textfield", extra_block_length_enabled);
}

void LiftSettingsDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    exchange->set_label_text("lifttypeb.radiobutton", tire_drive_text.c_str());
    exchange->string("name.textfield", &name, true);
    exchange->validate_with_callback("name.textfield", &validate_unique_section_name, &other_section_names);
    exchange->integer("lifttype.radiogroup", &lift_type);
    exchange->integer("motortype.radiogroup", &motor_type);
    auto* const units = unit_system().get();
    exchange->set_label_text("speedunit.label", units->speed_unit_name());
    exchange->converted_double("speed.textfield", &speed, units->speed_converter());
    auto const minimum_speed_in_unit = units->speed_to_unit(0.25);
    auto const maximum_speed_in_unit = units->speed_to_unit(70.0);
    exchange->validate_number_range_effect("speed.textfield", minimum_speed_in_unit, maximum_speed_in_unit);
    exchange->converted_double("accel.textfield", &acceleration, &GForceConverter::instance());
    exchange->validate_number_range_effect("accel.textfield", 0.0, 8.0);
    exchange->converted_double("decel.textfield", &deceleration, &GForceConverter::instance());
    exchange->validate_number_range_effect("decel.textfield", 0.0, 8.0);
    exchange->converted_double("extrablocklength.textfield", &extra_block_length, units->distance_converter());
    exchange->validate_number_minimum_effect("extrablocklength.textfield", 0.0);
    exchange->set_label_text("extrablocklengthunit.label", units->length_unit_name());
    if (shuttle_mode) {
        exchange->check_box("shuttlegentlesecondpass.checkbox", &shuttle_gentle_second_pass);
    } else {
        exchange->check_box("antirollback.checkbox", &anti_rollback);
        exchange->check_box("divecoastermode.checkbox", &dive_coaster_mode);
    }
    exchange->check_box("silentlift.checkbox", &silent_lift);
    exchange->check_box("noblock.checkbox", &no_block);
}

bool LiftSettingsDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) {
    if (event->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        return false;
    }
    if (!source->has_identifier("divecoastermode.checkbox") && !source->has_identifier("noblock.checkbox")) {
        return false;
    }
    update_control_states();
    return true;
}

void LiftSettingsDialog::help_requested() {
    HelpBrowser::open_page("pages/liftsettings.html");
}

}
