#include "nolimits/basic_special_track_properties_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/special_track_properties.hpp"

#include <string>

namespace nolimits {
BasicSpecialTrackPropertiesDialog::BasicSpecialTrackPropertiesDialog() {
    engine::FilePath const layout_path("base:data/gui/editor/element/specialtrackpropertieswindow.xml");
    load_path(layout_path, true);
}

void BasicSpecialTrackPropertiesDialog::help_requested() {
    HelpBrowser::open_page("pages/specialtracksettings.html");
}

void BasicSpecialTrackPropertiesDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    exchange->string("name.textfield", &properties.name, true);
    exchange->double_value("posx.textfield", &properties.position.x);
    exchange->double_value("posy.textfield", &properties.position.y);
    exchange->double_value("posz.textfield", &properties.position.z);
    exchange->double_value("rotx.textfield", &properties.rotation.x);
    exchange->double_value("roty.textfield", &properties.rotation.y);
    exchange->double_value("rotz.textfield", &properties.rotation.z);
    exchange->set_label_text("posxunit.label", unit_system().get()->length_unit_name());
    exchange->set_label_text("posyunit.label", unit_system().get()->length_unit_name());
    exchange->set_label_text("poszunit.label", unit_system().get()->length_unit_name());
    exchange->float_value("switchtime.textfield", &properties.switch_time);
    exchange->validate_number_range_effect("switchtime.textfield", 0.1, 100.0);
    exchange->check_box("lock.checkbox", &properties.locked);
}
}
