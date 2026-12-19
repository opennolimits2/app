#include "nolimits/transfer_table_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/help_browser.hpp"

#include <string>

namespace nolimits {
TransferTableDialog::TransferTableDialog() {
    {
        engine::FilePath const layout_path("base:data/gui/editor/element/transfertablepropertieswindow.xml");
        load_path(layout_path, true);
    }
    drop_angle = 12.34567;
}

void TransferTableDialog::update_controls() {
    auto* const window = this;
    auto combo = window->find_combo_box_view("displaystructure.combobox");
    if (combo.get() != nullptr) {
        combo->clear_items(false);
        combo->add_item("Simple", true);
        combo->add_item("Off", true);
        combo->refresh_items();
    }
    auto view = window->find_text_field_view("numberoftracks.textfield");
    if (view.get() != nullptr) {
        view->set_integer_range(minimum_track_count, maximum_track_count);
    }
    view = window->find_text_field_view("defaulttrack.textfield");
    if (view.get() != nullptr) {
        view->set_integer_range(1, maximum_track_count);
    }
    view = window->find_text_field_view("currenttrack.textfield");
    if (view.get() != nullptr) {
        view->set_integer_range(1, maximum_track_count);
    }
    window->set_view_visible("vertical.checkbox", false);
    Dialog::update_controls();
}

void TransferTableDialog::help_requested() {
    HelpBrowser::open_page("pages/transfertablesettings.html");
}

void TransferTableDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    exchange->integer("numberoftracks.textfield", &track_count);
    exchange->integer("defaulttrack.textfield", &default_track);
    exchange->integer("currenttrack.textfield", &current_track);
    exchange->integer("displaystructure.combobox", &display_structure);
    exchange->double_value("length.textfield", &length);
    exchange->set_label_text("lengthunit.label", unit_system().get()->length_unit_name());
    exchange->double_value("distance.textfield", &distance);
    exchange->set_label_text("distanceunit.label", unit_system().get()->length_unit_name());
}

bool TransferTableDialog::handle_pressed(engine::gui::GUIObject* source) {
    auto const pressed = source->has_identifier("specialtrackproperties.button");
    if (pressed) {
        edit_properties();
    }
    return pressed;
}
}
