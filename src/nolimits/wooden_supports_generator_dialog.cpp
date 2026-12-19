#include "nolimits/wooden_supports_generator_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_combo_box_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"

#include <cstdint>
#include <memory>
#include <new>

namespace nolimits {

WoodenSupportsGeneratorDialog::WoodenSupportsGeneratorDialog() {
    auto& styles = build_style_options.options;
    add_option(styles, "Simple", static_cast<std::uint8_t>(WoodenSupportBuildStyle::simple), true);
    add_option(styles, "Steeple", static_cast<std::uint8_t>(WoodenSupportBuildStyle::steeple), true);
    add_option(styles, "Chapel", static_cast<std::uint8_t>(WoodenSupportBuildStyle::chapel), true);
    add_option(styles, "Cathedral", static_cast<std::uint8_t>(WoodenSupportBuildStyle::cathedral), true);
    engine::FilePath const layout_path("base:data/gui/editor/supports/woodensupportsgeneratorwindow.xml");
    load_path(layout_path, true);
}

void WoodenSupportsGeneratorDialog::update_controls() {
    auto* const window = this;
    build_mode_choice = static_cast<std::int32_t>(options.build_mode);
    build_style_choice = build_style_options.index_from_value(build_style_options.mapped_value(static_cast<std::uint8_t>(options.build_style)));
    bent_spacing_choice = static_cast<std::int32_t>(options.bent_spacing);
    auto bent_spacing_view = window->find_combo_box_view("bentspacing.combobox");
    if (bent_spacing_view.get() != nullptr) {
        bent_spacing_view->clear_items(false);
        bent_spacing_view->add_item("9 ft", false);
        bent_spacing_view->add_item("6.25 ft", false);
        bent_spacing_view->add_item("4.5 ft", false);
        bent_spacing_view->refresh_items();
    }
    Dialog::update_controls();
}

bool WoodenSupportsGeneratorDialog::confirm_close(engine::gui::DialogResult reason) {
    auto const confirmed = Dialog::confirm_close(reason);
    if (!confirmed) {
        return confirmed;
    }
    options.build_mode = static_cast<WoodenSupportBuildMode>(build_mode_choice);
    options.build_style = static_cast<WoodenSupportBuildStyle>(build_style_options.value_at(build_style_choice));
    options.bent_spacing = static_cast<WoodenBentSpacing>(bent_spacing_choice);
    return confirmed;
}

void WoodenSupportsGeneratorDialog::help_requested() {
    HelpBrowser::open_page("pages/woodensupportgenerator.html");
}

void WoodenSupportsGeneratorDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->integer("buildmode.radiogroup", &build_mode_choice);
    exchange->integer("buildstyle.radiogroup", &build_style_choice);
    exchange->check_box("clearprevious.checkbox", &options.clear_previous);
    exchange->check_box("enablesupports.checkbox", &options.enable_supports);
    exchange->check_box("collisiondetection.checkbox", &options.collision_detection);
    exchange->check_box("ignorewaterlevel.checkbox", &options.ignore_water_level);
    exchange->check_box("lefthandrails.checkbox", &options.left_handrails);
    exchange->check_box("righthandrails.checkbox", &options.right_handrails);
    exchange->check_box("leftwidesupports.checkbox", &options.left_wide_supports);
    exchange->check_box("rightwidesupports.checkbox", &options.right_wide_supports);
    exchange->check_box("leftcatwalks.checkbox", &options.left_catwalks);
    exchange->check_box("rightcatwalks.checkbox", &options.right_catwalks);
    exchange->integer("bentspacing.combobox", &bent_spacing_choice);
}

}
