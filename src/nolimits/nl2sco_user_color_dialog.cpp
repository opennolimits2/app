#include "nolimits/nl2sco_user_color_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main.hpp"
#include "nolimits/multi_browser.hpp"

#include <cstdint>

namespace nolimits {
NL2SCOUserColorDialog::NL2SCOUserColorDialog() {
    engine::FilePath const layout_path("base:data/gui/editor/scenery/nl2scousercolorsetting.xml");
    load_path(layout_path, true);
}

void NL2SCOUserColorDialog::update_controls() {
    Dialog::update_controls();
    update_enabled_controls();
}

void NL2SCOUserColorDialog::update_enabled_controls() {
    auto* const window = this;
    auto enabled = false;
    if (!window->get_view_boolean("enable.checkbox", &enabled)) {
        return;
    }
    window->set_view_enabled("color.color", enabled);
    window->set_view_enabled("label.textfield", enabled);
    window->set_view_enabled("lights.textfield", enabled);
    if (enabled) {
        return;
    }
    window->set_view_string("label.textfield", "");
    window->set_view_string("lights.textfield", "");
}

bool NL2SCOUserColorDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        return false;
    }
    if (!source->has_identifier("enable.checkbox")) {
        return false;
    }
    update_enabled_controls();
    return true;
}

bool NL2SCOUserColorDialog::handle_pressed(engine::gui::GUIObject*) {
    return false;
}

void NL2SCOUserColorDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    exchange->check_box("enable.checkbox", &enabled);
    exchange->color("color.color", &color.default_color.channels);
    exchange->string("label.textfield", &color.label, true);
    exchange->string("lights.textfield", &color.light_sources, true);
}
}
