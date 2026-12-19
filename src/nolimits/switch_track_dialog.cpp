#include "nolimits/switch_track_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/help_browser.hpp"

#include <cstdint>

namespace nolimits {
SwitchTrackDialog::SwitchTrackDialog() {
    engine::FilePath const layout_path("base:data/gui/editor/element/switchtrackpropertieswindow.xml");
    load_path(layout_path, true);
}

void SwitchTrackDialog::update_controls() {
    auto* const window = this;
    auto combo = window->find_combo_box_view("displaystructure.combobox");
    if (combo.get() != nullptr) {
        combo->clear_items(false);
        combo->add_item("Simple", true);
        combo->add_item("Off", true);
        combo->refresh_items();
    }
    Dialog::update_controls();
    update_style_controls();
    auto view = window->find_text_field_view("defaulttrack.textfield");
    if (view.get() != nullptr) {
        view->set_integer_range(1, 2);
    }
    view = window->find_text_field_view("currenttrack.textfield");
    if (view.get() != nullptr) {
        view->set_integer_range(1, 2);
    }
}

void SwitchTrackDialog::update_style_controls() {
    auto* const window = this;
    auto const both_sides = direction == SwitchTrackSides::left_and_right;
    auto const shift_enabled = (can_shift_left_right && both_sides) || (can_shift_others && !both_sides);
    auto const rotate_vertical_enabled = (can_rotate_left_right_vertical && both_sides) || (can_rotate_others_vertical && !both_sides);
    auto const rotate_horizontal_enabled =
        (can_rotate_left_right_horizontal && both_sides) || (can_rotate_others_horizontal && !both_sides);
    window->set_view_enabled("shift.radiobutton", shift_enabled);
    window->set_view_enabled("rotatehorz.radiobutton", rotate_horizontal_enabled);
    window->set_view_enabled("rotatevert.radiobutton", rotate_vertical_enabled);
    if ((!rotate_vertical_enabled && style == SwitchMotion::roll) || (!rotate_horizontal_enabled && style == SwitchMotion::swing)) {
        style = SwitchMotion::shift;
        transfer_data(false, "style.radiogroup");
    }
}

void SwitchTrackDialog::help_requested() {
    HelpBrowser::open_page("pages/switchtracksettings.html");
}

void SwitchTrackDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    exchange->integer("defaulttrack.textfield", &default_track);
    exchange->integer("currenttrack.textfield", &current_track);
    auto direction_choice = static_cast<std::int32_t>(direction);
    exchange->integer("direction.radiogroup", &direction_choice);
    direction = static_cast<SwitchTrackSides>(direction_choice);
    auto style_choice = static_cast<std::int32_t>(style);
    exchange->integer("style.radiogroup", &style_choice);
    style = static_cast<SwitchMotion>(style_choice);
    exchange->integer("displaystructure.combobox", &display_structure);
}

bool SwitchTrackDialog::handle_pressed(engine::gui::GUIObject* source) {
    auto const pressed = source->has_identifier("specialtrackproperties.button");
    if (pressed) {
        edit_properties();
    }
    return pressed;
}

bool SwitchTrackDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) {
    if (event->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::integer_value_changed)) {
        return false;
    }
    if (!source->has_identifier("direction.radiogroup")) {
        return false;
    }
    transfer_data(true, nullptr);
    update_style_controls();
    return true;
}
}
