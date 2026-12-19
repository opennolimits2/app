#include "nolimits/environment_settings_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/park_session.hpp"

#include <cstdint>
#include <new>
#include <vector>

namespace nolimits {

namespace {

constexpr std::int32_t FIRST_MONTH = 1;
constexpr std::int32_t last_month = 12;
constexpr std::int32_t FIRST_DAY = 1;
constexpr std::int32_t last_day = 31;
constexpr std::int32_t FIRST_HOUR = 0;
constexpr std::int32_t last_hour = 23;
constexpr std::int32_t FIRST_MINUTE = 0;
constexpr std::int32_t last_minute = 59;

}

void EnvironmentSettingsDialog::clamp_text_field(char const* identifier, bool enabled, std::int32_t lowest, std::int32_t highest) {
    set_view_enabled(identifier, enabled);
    std::int32_t number = 0;
    if (!get_view_integer(identifier, &number)) {
        return;
    }
    auto const limited = number < highest ? number : highest;
    set_view_integer(identifier, limited > lowest ? limited : lowest);
}

EnvironmentSettingsDialog::EnvironmentSettingsDialog() {
    engine::FilePath const layout_path("base:data/gui/editor/experimental/environmentwindow.xml");
    load_path(layout_path, true);
}

void EnvironmentSettingsDialog::update_controls() {
    Dialog::update_controls();
    controls_ready = true;
    update_control_states();
}

void EnvironmentSettingsDialog::update_control_states() {
    auto* const window = this;
    auto enabled = false;
    if (window->get_view_boolean("overridedate.checkbox", &enabled)) {
        clamp_text_field("month.textfield", enabled, FIRST_MONTH, last_month);
        clamp_text_field("day.textfield", enabled, FIRST_DAY, last_day);
        clamp_text_field("hours.textfield", enabled, FIRST_HOUR, last_hour);
        clamp_text_field("minutes.textfield", enabled, FIRST_MINUTE, last_minute);
    }
    if (!window->get_view_boolean("overrideweather.checkbox", &enabled)) {
        return;
    }
    window->set_view_enabled("rainintensity.slider", enabled);
    window->set_view_enabled("snowintensity.slider", enabled);
    window->set_view_enabled("windintensity.slider", enabled);
    window->set_view_enabled("cloudintensity.slider", enabled);
    window->set_view_enabled("overcastintensity.slider", enabled);
    window->set_view_enabled("fogintensity.slider", enabled);
    window->set_view_enabled("thunderintensity.slider", enabled);
}

void EnvironmentSettingsDialog::exchange_data(engine::gui::DataExchange* exchange) {
    {
        auto const flags = engine::gui::PathFieldFlag::validated;
        auto const base = park_file_path();
        exchange->path("envfilepath", base, &environment_path, flags);
    }
    exchange->check_box("overridedate.checkbox", &override_date);
    exchange->byte("month.textfield", &date[0]);
    exchange->validate_integer_range_effect("month.textfield", FIRST_MONTH, last_month, false);
    exchange->byte("day.textfield", &date[1]);
    exchange->validate_integer_range_effect("day.textfield", FIRST_DAY, last_day, false);
    exchange->byte("hours.textfield", &date[2]);
    exchange->validate_integer_range_effect("hours.textfield", FIRST_HOUR, last_hour, false);
    exchange->byte("minutes.textfield", &date[3]);
    exchange->validate_integer_range_effect("minutes.textfield", FIRST_MINUTE, last_minute, false);
    exchange->check_box("overrideweather.checkbox", &override_weather);
    exchange->float_value("rainintensity.slider", &rain);
    exchange->float_value("snowintensity.slider", &snow);
    exchange->float_value("windintensity.slider", &wind);
    exchange->float_value("cloudintensity.slider", &cloud);
    exchange->float_value("overcastintensity.slider", &overcast);
    exchange->float_value("fogintensity.slider", &fog);
    exchange->float_value("thunderintensity.slider", &thunder);
}

void EnvironmentSettingsDialog::help_requested() {
    HelpBrowser::open_page("pages/environmentsettings.html");
}

bool EnvironmentSettingsDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        if (!source->has_identifier("overridedate.checkbox") && !source->has_identifier("overrideweather.checkbox")) {
            return false;
        }
        if (controls_ready) {
            update_control_states();
        }
        return true;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        return false;
    }
    if (!source->has_identifier("envfilebrowse")) {
        return false;
    }
    browse_environment_file();
    return true;
}

void EnvironmentSettingsDialog::browse_environment_file() {
    std::vector<engine::FilePath> chosen;
    MultiBrowserDialog* browser = nullptr;
    {
        auto const base = park_file_path();
        browser = open_environment_browser(true, "Park Base", base, false);
    }
    engine::FilePath current;
    {
        auto const base = park_file_path();
        get_view_path("envfilepath", base, &current);
    }
    if (!current.text.empty()) {
        chosen.push_back(current);
    }
    if (browser->run(&chosen, false) != engine::gui::DialogResult::accepted || chosen.empty()) {
        return;
    }
    auto const base = park_file_path();
    set_view_path("envfilepath", base, chosen.front(), false, true);
}

}
