#include "nolimits/tilt_element_properties_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/special_track_properties.hpp"
#include "nolimits/special_track_properties_dialog.hpp"

#include <string>

namespace nolimits {
TiltElementPropertiesDialog::TiltElementPropertiesDialog() {
    engine::FilePath const layout_path("base:data/gui/editor/element/tiltpropertieswindow.xml");
    load_path(layout_path, true);
}

void TiltElementPropertiesDialog::update_controls() {
    auto* const window = this;
    auto combo = window->find_combo_box_view("displaystructure.combobox");
    if (combo.get() != nullptr) {
        combo->clear_items(false);
        combo->add_item("Simple", true);
        combo->add_item("Off", true);
        combo->refresh_items();
    }
    Dialog::update_controls();
}

void TiltElementPropertiesDialog::help_requested() {
}

void TiltElementPropertiesDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    exchange->double_value("finalangle.textfield", &final_angle);
    exchange->double_value("predelay.textfield", &pre_delay);
    exchange->double_value("postdelay.textfield", &post_delay);
    exchange->float_value("switchtime.textfield", &properties.switch_time);
    exchange->double_value("length.textfield", &length);
    exchange->set_label_text("lengthunit.label", unit_system().get()->length_unit_name());
    exchange->integer("displaystructure.combobox", &display_structure);
}

bool TiltElementPropertiesDialog::handle_pressed(engine::gui::GUIObject* source) {
    auto const pressed = source->has_identifier("specialtrackproperties.button");
    if (pressed && transfer_data(true, "switchtime.textfield")) {
        edit_properties();
    }
    return pressed;
}
}
