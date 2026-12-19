#include "nolimits/storage_settings_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/section_name_validation.hpp"

#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

namespace {


}

StorageSettingsDialog::StorageSettingsDialog() {
    engine::FilePath const layout_path("base:data/gui/editor/track/storagesettings.xml");
    load_path(layout_path, true);
}

void StorageSettingsDialog::update_controls() {
    auto* const window = this;
    first_transport_text.append("*");
    second_transport_text.append("*");
    auto building_view = window->find_combo_box_view("building.combobox");
    if (building_view.get() != nullptr) {
        building_view->clear_items(false);
        building_view->add_item("None", false);
        building_view->add_item("Simple", false);
        building_view->refresh_items();
    }
    Dialog::update_controls();
    auto transport_checked = false;
    if (window->get_view_boolean("transport.checkbox", &transport_checked)) {
        window->set_view_enabled("transporttype.radiogroup", transport_checked);
    }
}

void StorageSettingsDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    exchange->set_label_text("transportdevice0.radiobutton", first_transport_text.c_str());
    exchange->set_label_text("transportdevice1.radiobutton", second_transport_text.c_str());
    exchange->string("name.textfield", &name, true);
    exchange->validate_with_callback("name.textfield", &validate_unique_section_name, &other_section_names);
    exchange->check_box("transport.checkbox", &transport_enabled);
    auto transport_choice = static_cast<std::int32_t>(transport_type);
    if (exchange->direction == DataExchangeDirection::to_controls && !transport_enabled) {
        transport_choice = -1;
    }
    exchange->integer("transporttype.radiogroup", &transport_choice);
    if (exchange->direction == DataExchangeDirection::from_controls) {
        if (transport_choice == -1) {
            transport_choice = 0;
        }
        transport_type = static_cast<TransportType>(transport_choice);
    }
    auto building_choice = static_cast<std::int32_t>(building);
    exchange->integer("building.combobox", &building_choice);
    building = static_cast<std::uint8_t>(building_choice);
    exchange->color("roof.color", &roof_color);
    exchange->color("frame.color", &frame_color);
    exchange->color("side.color", &side_color);
}

bool StorageSettingsDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) {
    if (event->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        return false;
    }
    if (!source->has_identifier("transport.checkbox")) {
        return false;
    }
    auto* const window = this;
    auto transport_checked = false;
    if (window->get_view_boolean("transport.checkbox", &transport_checked)) {
        window->set_view_enabled("transporttype.radiogroup", transport_checked);
    }
    window->set_view_integer("transporttype.radiogroup", transport_checked ? 0 : -1);
    return true;
}

void StorageSettingsDialog::help_requested() {
    HelpBrowser::open_page("pages/storagesettings.html");
}

}
