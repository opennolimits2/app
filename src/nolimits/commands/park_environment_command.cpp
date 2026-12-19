#include "nolimits/commands/park_environment_command.hpp"

#include "nolimits/environment.hpp"
#include "nolimits/environment_settings_dialog.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park.hpp"
#include "nolimits/weather.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::array<std::uint8_t, 4> FIRST_DATE = {1, 1, 0, 0};
}

float ParkEnvironmentCommand::dialog_wind_from_speed(float speed) {
    auto const scaled = beaufort_from_wind_speed(static_cast<double>(speed)) / 12.0;
    auto const capped = scaled < 1.0 ? scaled : 1.0;
    return static_cast<float>(scaled > 0.0 ? capped : 0.0);
}

ParkEnvironmentCommand::ParkEnvironmentCommand(Park* owner) : ParkCommand(owner) {
    first_execution = true;
    date = FIRST_DATE;
    previous_date = FIRST_DATE;
}

bool ParkEnvironmentCommand::execute(engine::JobState*) {
    if (first_execution) {
        set_name("Park Environment");
        first_execution = false;
        engine::IntrusivePointer<EnvironmentSettingsDialog> const dialog{new EnvironmentSettingsDialog()};
        previous_environment_path.assign(park->environment_path());
        park->date_override(&previous_override_date, &previous_date);
        park->weather_override(&previous_override_weather, &rain.previous, &snow.previous, &wind.previous, &fog.previous, &cloud.previous,
                               &overcast.previous, &thunder.previous);
        dialog->environment_path.assign(previous_environment_path);
        dialog->override_date = previous_override_date;
        dialog->date = previous_date;
        dialog->override_weather = previous_override_weather;
        dialog->rain = rain.previous;
        dialog->snow = snow.previous;
        dialog->wind = dialog_wind_from_speed(wind.previous);
        dialog->fog = static_cast<float>(fog_slider_value(static_cast<double>(fog.previous)));
        dialog->cloud = cloud.previous;
        dialog->overcast = overcast.previous;
        dialog->thunder = thunder.previous;
        if (!dialog->override_date) {
            auto const* const environment = park->environment.get();
            if (environment->dynamic_sky != 0) {
                dialog->date = {environment->month, environment->day, environment->hours, environment->minutes};
            }
        }
        if (!dialog->override_weather) {
            auto const* const environment = park->environment.get();
            dialog->rain = environment->rain_intensity;
            dialog->snow = environment->snow_intensity;
            dialog->wind = dialog_wind_from_speed(environment->wind_speed);
            dialog->fog = static_cast<float>(fog_slider_value(static_cast<double>(environment->fog_density)));
            dialog->cloud = environment->dynamic_cloud_coverage;
            dialog->overcast = environment->overcast_intensity;
            dialog->thunder = environment->thunder_intensity;
        }
        auto const result = dialog->run_modal();
        if (result != engine::gui::DialogResult::accepted) {
            return false;
        }
        environment_path.assign(dialog->environment_path);
        override_date = dialog->override_date;
        date = dialog->date;
        override_weather = dialog->override_weather;
        rain.current = dialog->rain;
        snow.current = dialog->snow;
        wind.current = static_cast<float>(wind_speed_from_beaufort(static_cast<double>(dialog->wind * 12.0f)));
        fog.current = static_cast<float>(fog_density_from_slider_value(static_cast<double>(dialog->fog)));
        cloud.current = dialog->cloud;
        overcast.current = dialog->overcast;
        thunder.current = dialog->thunder;
    }
    park->set_environment_path(environment_path);
    park->set_date_override(override_date, &date);
    park->set_weather_override(override_weather, rain.current, snow.current, wind.current, fog.current, cloud.current, overcast.current,
                               thunder.current);
    park->apply_environment();
    return true;
}

void ParkEnvironmentCommand::undo(engine::JobState*) {
    park->set_environment_path(previous_environment_path);
    park->set_date_override(previous_override_date, &previous_date);
    park->set_weather_override(previous_override_weather, rain.previous, snow.previous, wind.previous, fog.previous, cloud.previous,
                               overcast.previous, thunder.previous);
    park->apply_environment();
}
}
