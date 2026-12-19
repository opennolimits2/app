#include "nolimits/force_vector_designer_setup_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/force_vector_designer_dialog.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/unit_system_calls.hpp"

#include <cstdint>
#include <new>

namespace nolimits {

namespace {

constexpr auto ROLL_GAP = -0.1;
constexpr auto POSITIVE_ROLL_GAP = 0.1;

}

void ForceVectorDesignerSetupDialog::fill_spline_combo(engine::gui::ComboBoxView* combo) {
    combo->clear_items(false);
    combo->add_item("Linear", false);
    combo->add_item("Hermite", false);
    combo->add_item("Natural Cubic", true);
}

ForceVectorDesignerSetupDialog::ForceVectorDesignerSetupDialog() {
    settings.reset();
    engine::FilePath const layout_path("base:data/gui/editor/experimental/forcevectordesignersetupwindow.xml");
    load_path(layout_path, true);
}

void ForceVectorDesignerSetupDialog::update_controls() {
    auto& window = *this;
    auto vertical = window.find_combo_box_view("vertsplinetype.combobox");
    if (vertical.get() != nullptr) {
        fill_spline_combo(vertical.get());
    }
    auto horizontal = window.find_combo_box_view("horzsplinetype.combobox");
    vertical.reset();
    if (horizontal.get() != nullptr) {
        fill_spline_combo(horizontal.get());
    }
    auto roll = window.find_combo_box_view("rollsplinetype.combobox");
    horizontal.reset();
    if (roll.get() != nullptr) {
        fill_spline_combo(roll.get());
    }
    vertical_spline_selection = static_cast<std::int32_t>(settings.vertical_spline_type);
    horizontal_spline_selection = static_cast<std::int32_t>(settings.horizontal_spline_type);
    roll_spline_selection = static_cast<std::int32_t>(settings.roll_spline_type);
    Dialog::update_controls();
}

bool ForceVectorDesignerSetupDialog::confirm_close(engine::gui::DialogResult reason) {
    auto const confirmed = Dialog::confirm_close(reason);
    if (confirmed) {
        settings.vertical_spline_type = static_cast<SplineInterpolationType>(vertical_spline_selection);
        settings.horizontal_spline_type = static_cast<SplineInterpolationType>(horizontal_spline_selection);
        settings.roll_spline_type = static_cast<SplineInterpolationType>(roll_spline_selection);
    }
    return confirmed;
}

void ForceVectorDesignerSetupDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    exchange->integer("vertsplinetype.combobox", &vertical_spline_selection);
    exchange->integer("horzsplinetype.combobox", &horizontal_spline_selection);
    exchange->integer("rollsplinetype.combobox", &roll_spline_selection);
    exchange->converted_double("stallspeed.textfield", &settings.stall_speed, unit_system().get()->speed_converter());
    auto const minimum_stall_speed = unit_system().get()->speed_to_unit(0.0);
    auto const maximum = unit_system().get()->speed_to_unit(250.0 / 9.0);
    exchange->validate_number_range_effect("stallspeed.textfield", minimum_stall_speed, maximum);
    exchange->set_label_text("stallspeedunit.label", unit_system().get()->speed_unit_name());
    exchange->double_value("minvert.textfield", &settings.minimum_vertical_g_force);
    exchange->validate_number_range_effect("minvert.textfield", -8.0, 8.0);
    exchange->double_value("maxvert.textfield", &settings.maximum_vertical_g_force);
    exchange->validate_number_range_effect("maxvert.textfield", -8.0, 8.0);
    exchange->double_value("minhorz.textfield", &settings.minimum_horizontal_g_force);
    exchange->validate_number_range_effect("minhorz.textfield", -8.0, 8.0);
    exchange->double_value("maxhorz.textfield", &settings.maximum_horizontal_g_force);
    exchange->validate_number_range_effect("maxhorz.textfield", -8.0, 8.0);
    exchange->double_value("minrelroll.textfield", &settings.minimum_relative_roll);
    exchange->validate_number_range_effect("minrelroll.textfield", -1000.0, ROLL_GAP);
    exchange->double_value("maxrelroll.textfield", &settings.maximum_relative_roll);
    exchange->validate_number_range_effect("maxrelroll.textfield", POSITIVE_ROLL_GAP, 1000.0);
    exchange->double_value("minabsroll.textfield", &settings.minimum_absolute_roll);
    exchange->validate_number_range_effect("minabsroll.textfield", -360.0, ROLL_GAP);
    exchange->double_value("maxabsroll.textfield", &settings.maximum_absolute_roll);
    exchange->validate_number_range_effect("maxabsroll.textfield", POSITIVE_ROLL_GAP, 360.0);
    exchange->integer("samplingfreq.textfield", &settings.sampling_frequency);
    exchange->validate_integer_range_effect("samplingfreq.textfield", 50, 1000, false);
}

}
