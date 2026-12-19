#include "nolimits/wooden_supports_generator_local_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"

#include <cstdint>
#include <new>

namespace nolimits {

void WoodenSupportsGeneratorLocalDialog::exchange_flag(engine::gui::DataExchange* exchange, char const* name, WoodenSupportFlag& flags, WoodenSupportFlag flag) {
    auto const before = has_flag(flags, flag);
    auto checked = before;
    exchange->check_box(name, &checked);
    if (checked == before) {
        return;
    }
    flags = with_flag(flags, flag, checked);
}

WoodenSupportsGeneratorLocalDialog::WoodenSupportsGeneratorLocalDialog() {
    engine::FilePath const layout_path("base:data/gui/editor/supports/woodensupportsgeneratorlocalwindow.xml");
    load_path(layout_path, true);
}

void WoodenSupportsGeneratorLocalDialog::update_controls() {
    auto* const window = this;
    auto bent_spacing_view = window->find_combo_box_view("bentspacing.combobox");
    if (bent_spacing_view.get() != nullptr) {
        bent_spacing_view->clear_items(false);
        bent_spacing_view->add_item("9 ft", false);
        bent_spacing_view->add_item("6.25 ft", false);
        bent_spacing_view->add_item("4.5 ft", false);
        bent_spacing_view->refresh_items();
    }
    auto const spacing = wooden_bent_spacing(wooden_support_flags);
    bent_spacing_choice = spacing < WoodenBentSpacing::four_and_a_half_feet ? spacing : WoodenBentSpacing::four_and_a_half_feet;
    bent_spacing_option = options.bent_spacing;
    Dialog::update_controls();
    update_control_states();
}

void WoodenSupportsGeneratorLocalDialog::update_control_states() {
    auto* const window = this;
    auto individual = false;
    window->get_view_boolean("individual.checkbox", &individual);
    if (!individual) {
        window->set_view_boolean("enablesupports.checkbox", options.enable_supports);
        window->set_view_boolean("collisiondetection.checkbox", options.collision_detection);
        window->set_view_boolean("lefthandrails.checkbox", options.left_handrails);
        window->set_view_boolean("righthandrails.checkbox", options.right_handrails);
        window->set_view_boolean("leftwidesupports.checkbox", options.left_wide_supports);
        window->set_view_boolean("rightwidesupports.checkbox", options.right_wide_supports);
        window->set_view_boolean("leftcatwalks.checkbox", options.left_catwalks);
        window->set_view_boolean("rightcatwalks.checkbox", options.right_catwalks);
        window->set_view_integer("bentspacing.combobox", static_cast<std::int32_t>(bent_spacing_option));
    }
    window->set_view_enabled("enablesupports.checkbox", individual);
    window->set_view_enabled("collisiondetection.checkbox", individual);
    window->set_view_enabled("lefthandrails.checkbox", individual);
    window->set_view_enabled("righthandrails.checkbox", individual);
    window->set_view_enabled("leftwidesupports.checkbox", individual);
    window->set_view_enabled("rightwidesupports.checkbox", individual);
    window->set_view_enabled("leftcatwalks.checkbox", individual);
    window->set_view_enabled("rightcatwalks.checkbox", individual);
    window->set_view_enabled("bentspacing.combobox", individual);
}

bool WoodenSupportsGeneratorLocalDialog::confirm_close(engine::gui::DialogResult reason) {
    auto const confirmed = Dialog::confirm_close(reason);
    if (!confirmed) {
        return confirmed;
    }
    auto const flags = wooden_support_flags & ~WoodenSupportFlag::bent_spacing;
    wooden_support_flags = flags;
    if (bent_spacing_choice == WoodenBentSpacing::six_and_a_quarter_feet) {
        wooden_support_flags = WoodenSupportFlag::bent_spacing_six_and_a_quarter_feet | flags;
    } else if (bent_spacing_choice == WoodenBentSpacing::four_and_a_half_feet) {
        wooden_support_flags = WoodenSupportFlag::bent_spacing_four_and_a_half_feet | flags;
    }
    return confirmed;
}

void WoodenSupportsGeneratorLocalDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange_flag(exchange, "enablesupports.checkbox", wooden_support_flags, WoodenSupportFlag::enable_supports);
    exchange_flag(exchange, "collisiondetection.checkbox", wooden_support_flags, WoodenSupportFlag::collision_detection);
    exchange_flag(exchange, "lefthandrails.checkbox", wooden_support_flags, WoodenSupportFlag::left_handrails);
    exchange_flag(exchange, "righthandrails.checkbox", wooden_support_flags, WoodenSupportFlag::right_handrails);
    exchange_flag(exchange, "leftwidesupports.checkbox", wooden_support_flags, WoodenSupportFlag::left_wide_supports);
    exchange_flag(exchange, "rightwidesupports.checkbox", wooden_support_flags, WoodenSupportFlag::right_wide_supports);
    exchange_flag(exchange, "leftcatwalks.checkbox", wooden_support_flags, WoodenSupportFlag::left_catwalks);
    exchange_flag(exchange, "rightcatwalks.checkbox", wooden_support_flags, WoodenSupportFlag::right_catwalks);
    exchange_flag(exchange, "individual.checkbox", wooden_support_flags, WoodenSupportFlag::individual);
    auto bent_spacing_value = static_cast<std::int32_t>(bent_spacing_choice);
    exchange->integer("bentspacing.combobox", &bent_spacing_value);
    bent_spacing_choice = static_cast<WoodenBentSpacing>(bent_spacing_value);
}

bool WoodenSupportsGeneratorLocalDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) {
    if (event->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        return false;
    }
    if (!source->has_identifier("individual.checkbox")) {
        return false;
    }
    update_control_states();
    return true;
}

void WoodenSupportsGeneratorLocalDialog::help_requested() {
    HelpBrowser::open_page("pages/woodensupportgenerator.html");
}

}
