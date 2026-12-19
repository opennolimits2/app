#include "nolimits/transport_settings_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/text_field_view.hpp"
#include "nolimits/g_force_converter.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/section_name_validation.hpp"
#include "nolimits/unit_system_calls.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t PASSES_MINIMUM = 0;
constexpr std::int32_t PASSES_MAXIMUM = 0xff;

constexpr auto MINIMUM_SPEED = 0.25;
constexpr auto MAXIMUM_SPEED = 70.0;
}

TransportSettingsDialog::TransportSettingsDialog() {
    engine::FilePath const layout_path("base:data/gui/editor/track/transportsettings.xml");
    load_path(layout_path, true);
}

void TransportSettingsDialog::update_controls() {
    auto* const window = this;
    friction_tire_text.append("*");
    linear_motor_text.append("*");
    auto passes_view = window->find_text_field_view("shuttlespeedinguppasses.textfield");
    if (passes_view.get() != nullptr) {
        if (shuttle_mode) {
            passes_view->set_value_type(engine::gui::TextFieldValueType::integer);
            passes_view->set_integer_range(PASSES_MINIMUM, PASSES_MAXIMUM);
        } else {
            passes_view->set_value_type(engine::gui::TextFieldValueType::plain);
            passes_view->set_string_value_checked("");
        }
    }
    Dialog::update_controls();
    update_control_states();
}

void TransportSettingsDialog::update_control_states() {
    auto* const window = this;
    auto speeding_down_checked = false;
    window->get_view_boolean("shuttlespeedingdown.checkbox", &speeding_down_checked);
    window->set_view_enabled("shuttlespeedingdown.checkbox", shuttle_mode);
    window->set_view_enabled("shuttlespeedingdownminspeed.textfield", shuttle_mode && speeding_down_checked);
    window->set_view_enabled("shuttlespeedinguppasses.textfield", shuttle_mode);
    window->set_view_enabled("shuttlespeedinguppasses.spinbutton", shuttle_mode);
    auto minimum_speed_view = window->find_text_field_view("shuttlespeedingdownminspeed.textfield");
    if (minimum_speed_view.get() == nullptr) {
        return;
    }
    auto* const view = minimum_speed_view.get();
    if (shuttle_mode && speeding_down_checked != 0) {
        if (view->value_type == engine::gui::TextFieldValueType::plain) {
            view->set_value_type(engine::gui::TextFieldValueType::number);
            view->set_numeric_value(0.0);
        }
    } else {
        view->set_value_type(engine::gui::TextFieldValueType::plain);
        view->set_string_value_checked("");
    }
}

void TransportSettingsDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    exchange->set_label_text("transportatype.radiobutton", friction_tire_text.c_str());
    exchange->set_label_text("transportbtype.radiobutton", linear_motor_text.c_str());
    exchange->string("name.textfield", &name, true);
    exchange->validate_with_callback("name.textfield", &validate_unique_section_name, &other_section_names);
    auto transport_choice = static_cast<std::int32_t>(transport_type);
    exchange->integer("transporttype.radiogroup", &transport_choice);
    transport_type = static_cast<TransportType>(transport_choice);
    auto* const units = unit_system().get();
    exchange->set_label_text("speedunit.label", units->speed_unit_name());
    exchange->converted_double("speed.textfield", &speed, units->speed_converter());
    auto minimum_speed_in_unit = units->speed_to_unit(MINIMUM_SPEED);
    auto const maximum_speed_in_unit = units->speed_to_unit(MAXIMUM_SPEED);
    exchange->validate_number_range_effect("speed.textfield", minimum_speed_in_unit, maximum_speed_in_unit);
    exchange->converted_double("accel.textfield", &acceleration, &GForceConverter::instance());
    exchange->validate_number_range_effect("accel.textfield", 0.0, 8.0);
    exchange->converted_double("decel.textfield", &deceleration, &GForceConverter::instance());
    exchange->validate_number_range_effect("decel.textfield", 0.0, 8.0);
    exchange->set_label_text("shuttlespeedingdownspeedunit.label", units->speed_unit_name());
    if (!shuttle_mode) {
        return;
    }
    exchange->check_box("shuttlespeedingdown.checkbox", &shuttle_speeding_down);
    auto speeding_down_checked = false;
    get_view_boolean("shuttlespeedingdown.checkbox", &speeding_down_checked);
    if (speeding_down_checked) {
        exchange->converted_double("shuttlespeedingdownminspeed.textfield", &shuttle_speeding_down_minimum_speed,
                                   units->speed_converter());
        minimum_speed_in_unit = units->speed_to_unit(MINIMUM_SPEED);
        auto const maximum_in_unit = units->speed_to_unit(MAXIMUM_SPEED);
        exchange->validate_number_range_effect("shuttlespeedingdownminspeed.textfield", minimum_speed_in_unit, maximum_in_unit);
    }
    exchange->integer("shuttlespeedinguppasses.textfield", &shuttle_speeding_up_passes);
}

bool TransportSettingsDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) {
    if (event->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        return false;
    }
    if (!source->has_identifier("shuttlespeedingdown.checkbox")) {
        return false;
    }
    update_control_states();
    return true;
}

void TransportSettingsDialog::help_requested() {
    HelpBrowser::open_page("pages/transportsettings.html");
}
}
