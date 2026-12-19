#include "nolimits/dynamic_day_sim.hpp"

#include "engine/color.hpp"
#include "engine/color_space.hpp"
#include "engine/engine.hpp"
#include "engine/entity.hpp"
#include "engine/graph_tools.hpp"
#include "engine/render_pass_creation.hpp"
#include "engine/renderer_context.hpp"
#include "engine/scalar_math.hpp"
#include "engine/sun_entity.hpp"
#include "engine/system.hpp"
#include "engine/tick_entity_data.hpp"
#include "nolimits/dynamic_skybox_computation.hpp"
#include "nolimits/main_render_view.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_environment.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/simulation_step.hpp"
#include "nolimits/weather.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

namespace nolimits {
DynamicDaySimManager::~DynamicDaySimManager() {
    unregister_tick_entity(this);
}

namespace {
constexpr auto J2000_JULIAN_DAY = 2451545.0;

struct FloatCurveSetup {
    engine::FloatCurve DynamicDaySimManager::* curve;
    std::size_t reserved_keys;
    std::span<engine::FloatCurveKey const> keys;
};

struct Vector2CurveSetup {
    engine::Vector2Curve DynamicDaySimManager::* curve;
    std::size_t reserved_keys;
    std::span<engine::Vector2CurveKey const> keys;
};

double julian_day_from_time(std::time_t time) {
    return static_cast<double>(time) / 86400.0 + 2440587.5;
}

constexpr std::array<engine::FloatCurveKey, 2> MOON_DIMMING_BY_SUN_ELEVATION_KEYS = {{
    {.position = engine::radians(-15.0f), .value = 1.0f},
    {.position = engine::radians(-3.0f), .value = 0.0f},
}};

constexpr std::array<engine::FloatCurveKey, 5> SUN_DIFFUSE_VALUE_BY_ELEVATION_KEYS = {{
    {.position = -0.21991149f, .value = 0.0f},
    {.position = 0.0f, .value = 0.15f},
    {.position = engine::radians(27.0f), .value = 1.12f},
    {.position = engine::radians(45.0f), .value = 1.615f},
    {.position = engine::radians(90.0f), .value = 1.7f},
}};

constexpr std::array<engine::FloatCurveKey, 6> SUN_DIFFUSE_HUE_BY_ELEVATION_KEYS = {{
    {.position = engine::radians(-36.0f), .value = 45.0f},
    {.position = engine::radians(-8.0f), .value = 22.0f},
    {.position = 0.0f, .value = 19.0f},
    {.position = engine::radians(15.0f), .value = 30.0f},
    {.position = engine::radians(23.0f), .value = 36.0f},
    {.position = engine::radians(38.0f), .value = 45.0f},
}};

constexpr std::array<engine::FloatCurveKey, 8> SUN_DIFFUSE_SATURATION_BY_ELEVATION_KEYS = {{
    {.position = engine::radians(-18.0f), .value = 0.65f},
    {.position = engine::radians(-4.5f), .value = 0.67f},
    {.position = 0.0f, .value = 0.76f},
    {.position = 0.25132743f, .value = 0.6f},
    {.position = engine::radians(23.0f), .value = 0.4f},
    {.position = engine::radians(35.0f), .value = 0.3f},
    {.position = engine::radians(45.0f), .value = 0.24f},
    {.position = engine::radians(90.0f), .value = 0.15f},
}};

constexpr std::array<engine::FloatCurveKey, 6> SUN_AMBIENT_VALUE_BY_ELEVATION_KEYS = {{
    {.position = engine::radians(-18.0f), .value = 0.0f},
    {.position = engine::radians(-8.0f), .value = 0.04f},
    {.position = engine::radians(-4.0f), .value = 0.06f},
    {.position = engine::radians(18.0f), .value = 0.1806f},
    {.position = engine::radians(27.0f), .value = 0.3135f},
    {.position = engine::radians(90.0f), .value = 0.341f},
}};

constexpr std::array<engine::FloatCurveKey, 2> SUN_AMBIENT_HUE_BY_ELEVATION_KEYS = {{
    {.position = 0.0f, .value = 225.0f},
    {.position = engine::radians(90.0f), .value = 225.0f},
}};

constexpr std::array<engine::FloatCurveKey, 3> SUN_AMBIENT_SATURATION_BY_ELEVATION_KEYS = {{
    {.position = engine::radians(-18.0f), .value = 0.1f},
    {.position = 0.0f, .value = 0.41f},
    {.position = engine::radians(90.0f), .value = 0.41f},
}};

constexpr std::array<engine::FloatCurveKey, 8> SKY_HUE_BY_ELEVATION_KEYS = {{
    {.position = engine::radians(-18.0f), .value = 207.0f},
    {.position = 0.0f, .value = 77.0f},
    {.position = 0.10000736f, .value = 77.0f},
    {.position = 0.30019662f, .value = 77.0f},
    {.position = engine::radians(20.0f), .value = 100.0f},
    {.position = 0.3996804f, .value = 186.0f},
    {.position = 0.50003684f, .value = 202.0f},
    {.position = 0.9499827f, .value = 207.0f},
}};

constexpr std::array<engine::Vector2CurveKey, 8> SKY_SATURATION_BY_ELEVATION_KEYS = {{
    {.position = engine::radians(-54.0f), .value = {.x = 0.0f, .y = 0.0f}},
    {.position = engine::radians(-27.0f), .value = {.x = 0.21f, .y = 0.21f}},
    {.position = 0.0f, .value = {.x = 0.22f, .y = 0.22f}},
    {.position = 0.10000736f, .value = {.x = 0.15f, .y = 0.15f}},
    {.position = engine::radians(18.0f), .value = {.x = 0.065f, .y = 0.065f}},
    {.position = engine::radians(20.0f), .value = {.x = 0.02f, .y = 0.02f}},
    {.position = 0.44994587f, .value = {.x = 0.15f, .y = 0.08f}},
    {.position = engine::radians(90.0f), .value = {.x = 0.32f, .y = 0.1f}},
}};

constexpr std::array<engine::Vector2CurveKey, 7> SKY_VALUE_BY_ELEVATION_KEYS = {{
    {.position = engine::radians(-18.0f), .value = {.x = 0.088f, .y = 0.088f}},
    {.position = 0.0f, .value = {.x = 0.088f, .y = 0.088f}},
    {.position = engine::radians(18.0f), .value = {.x = 0.82500005f, .y = 0.82500005f}},
    {.position = 0.6000442f, .value = {.x = 1.232f, .y = 0.968f}},
    {.position = 0.78016216f, .value = {.x = 1.3195001f, .y = 1.001f}},
    {.position = 0.97912973f, .value = {.x = 1.395f, .y = 1.023f}},
    {.position = engine::radians(90.0f), .value = {.x = 1.4725f, .y = 1.0450001f}},
}};

constexpr std::array<engine::FloatCurveKey, 8> OVERCAST_HUE_BY_ELEVATION_KEYS = {{
    {.position = engine::radians(-36.0f), .value = 200.0f},
    {.position = 0.0f, .value = 200.0f},
    {.position = 0.10000736f, .value = 200.0f},
    {.position = 0.30019662f, .value = 200.0f},
    {.position = engine::radians(20.0f), .value = 200.0f},
    {.position = 0.3996804f, .value = 200.0f},
    {.position = 0.50003684f, .value = 202.0f},
    {.position = 0.9499827f, .value = 212.0f},
}};

constexpr std::array<engine::FloatCurveKey, 8> OVERCAST_SATURATION_BY_ELEVATION_KEYS = {{
    {.position = engine::radians(-54.0f), .value = 0.075f},
    {.position = engine::radians(-27.0f), .value = 0.075f},
    {.position = 0.0f, .value = 0.075f},
    {.position = 0.10000736f, .value = 0.075f},
    {.position = engine::radians(18.0f), .value = 0.075f},
    {.position = engine::radians(20.0f), .value = 0.01f},
    {.position = 0.44994587f, .value = 0.12f},
    {.position = engine::radians(90.0f), .value = 0.22f},
}};

constexpr std::array<engine::FloatCurveKey, 7> OVERCAST_VALUE_BY_ELEVATION_KEYS = {{
    {.position = engine::radians(-18.0f), .value = 0.1f},
    {.position = 0.0f, .value = 0.1f},
    {.position = engine::radians(18.0f), .value = 0.6375f},
    {.position = 0.6000442f, .value = 0.748f},
    {.position = 0.78016216f, .value = 0.7735f},
    {.position = 0.97912973f, .value = 0.7905f},
    {.position = engine::radians(90.0f), .value = 0.8075f},
}};

constexpr std::array<engine::FloatCurveKey, 2> SKY_VALUE_BY_CLOUD_INTENSITY_KEYS = {{
    {.position = 0.0f, .value = 1.0f},
    {.position = 1.0f, .value = 0.75f},
}};

constexpr std::array<engine::FloatCurveKey, 4> SUN_DIFFUSE_VALUE_BY_FOG_KEYS = {{
    {.position = 0.0f, .value = 1.0f},
    {.position = 0.006f, .value = 1.0f},
    {.position = 0.01f, .value = 0.9f},
    {.position = 0.05f, .value = 0.5f},
}};

constexpr std::array<engine::FloatCurveKey, 4> SUN_AMBIENT_VALUE_BY_FOG_KEYS = {{
    {.position = 0.0f, .value = 1.0f},
    {.position = 0.006f, .value = 1.0f},
    {.position = 0.01f, .value = 1.1f},
    {.position = 0.05f, .value = 1.5f},
}};

constexpr std::array<engine::FloatCurveKey, 2> SUN_DIFFUSE_VALUE_BY_OVERCAST_KEYS = {{
    {.position = 0.0f, .value = 1.0f},
    {.position = 1.0f, .value = 0.2f},
}};

constexpr std::array<engine::FloatCurveKey, 2> SUN_AMBIENT_VALUE_BY_OVERCAST_KEYS = {{
    {.position = 0.0f, .value = 1.0f},
    {.position = 1.0f, .value = 1.2f},
}};

constexpr std::array<engine::FloatCurveKey, 2> SUN_DIFFUSE_SATURATION_BY_OVERCAST_KEYS = {{
    {.position = 0.0f, .value = 1.0f},
    {.position = 1.0f, .value = 0.0f},
}};

constexpr std::array<engine::FloatCurveKey, 2> SUN_AMBIENT_SATURATION_BY_OVERCAST_KEYS = {{
    {.position = 0.0f, .value = 1.0f},
    {.position = 1.0f, .value = 0.6f},
}};

constexpr std::array<engine::FloatCurveKey, 3> SKYBOX_BLEND_BY_ELEVATION_KEYS = {{
    {.position = engine::radians(-27.0f), .value = 1.0f},
    {.position = 0.0f, .value = 0.3f},
    {.position = engine::radians(18.0f), .value = 0.0f},
}};

constexpr std::array<engine::FloatCurveKey, 2> MOON_HUE_BY_ELEVATION_KEYS = {{
    {.position = 0.0f, .value = 220.0f},
    {.position = engine::radians(90.0f), .value = 220.0f},
}};

constexpr std::array<engine::FloatCurveKey, 2> MOON_DIFFUSE_SATURATION_BY_ELEVATION_KEYS = {{
    {.position = 0.0f, .value = 0.63f},
    {.position = engine::radians(90.0f), .value = 0.63f},
}};

constexpr std::array<engine::FloatCurveKey, 2> MOON_AMBIENT_SATURATION_BY_ELEVATION_KEYS = {{
    {.position = 0.0f, .value = 0.63f},
    {.position = engine::radians(90.0f), .value = 0.63f},
}};

constexpr std::array<engine::FloatCurveKey, 5> MOON_AMBIENT_VALUE_BY_ELEVATION_KEYS = {{
    {.position = 0.0f, .value = 0.018f},
    {.position = engine::radians(22.5f), .value = 0.018382683f},
    {.position = engine::radians(45.0f), .value = 0.018707106f},
    {.position = engine::radians(67.5f), .value = 0.018923879f},
    {.position = engine::radians(90.0f), .value = 0.019f},
}};

constexpr std::array<engine::FloatCurveKey, 3> MOON_DIFFUSE_VALUE_BY_ELEVATION_KEYS = {{
    {.position = 0.0f, .value = 0.0f},
    {.position = engine::radians(9.0f), .value = 0.055f},
    {.position = engine::radians(90.0f), .value = 0.08f},
}};

constexpr std::array FLOAT_CURVE_SETUPS = {
    FloatCurveSetup{&DynamicDaySimManager::moon_dimming_by_sun_elevation, 2, MOON_DIMMING_BY_SUN_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::sun_diffuse_value_by_elevation, 5, SUN_DIFFUSE_VALUE_BY_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::sun_diffuse_hue_by_elevation, 6, SUN_DIFFUSE_HUE_BY_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::sun_diffuse_saturation_by_elevation, 8, SUN_DIFFUSE_SATURATION_BY_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::sun_ambient_value_by_elevation, 6, SUN_AMBIENT_VALUE_BY_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::sun_ambient_hue_by_elevation, 2, SUN_AMBIENT_HUE_BY_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::sun_ambient_saturation_by_elevation, 3, SUN_AMBIENT_SATURATION_BY_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::sky_hue_by_elevation, 8, SKY_HUE_BY_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::overcast_hue_by_elevation, 0, OVERCAST_HUE_BY_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::overcast_saturation_by_elevation, 0, OVERCAST_SATURATION_BY_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::overcast_value_by_elevation, 0, OVERCAST_VALUE_BY_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::sky_value_by_cloud_intensity, 0, SKY_VALUE_BY_CLOUD_INTENSITY_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::sun_diffuse_value_by_fog, 0, SUN_DIFFUSE_VALUE_BY_FOG_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::sun_ambient_value_by_fog, 0, SUN_AMBIENT_VALUE_BY_FOG_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::sun_diffuse_value_by_overcast, 0, SUN_DIFFUSE_VALUE_BY_OVERCAST_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::sun_ambient_value_by_overcast, 0, SUN_AMBIENT_VALUE_BY_OVERCAST_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::sun_diffuse_saturation_by_overcast, 0, SUN_DIFFUSE_SATURATION_BY_OVERCAST_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::sun_ambient_saturation_by_overcast, 0, SUN_AMBIENT_SATURATION_BY_OVERCAST_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::skybox_blend_by_elevation, 0, SKYBOX_BLEND_BY_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::moon_hue_by_elevation, 0, MOON_HUE_BY_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::moon_diffuse_saturation_by_elevation, 0, MOON_DIFFUSE_SATURATION_BY_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::moon_ambient_saturation_by_elevation, 0, MOON_AMBIENT_SATURATION_BY_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::moon_ambient_value_by_elevation, 0, MOON_AMBIENT_VALUE_BY_ELEVATION_KEYS},
    FloatCurveSetup{&DynamicDaySimManager::moon_diffuse_value_by_elevation, 0, MOON_DIFFUSE_VALUE_BY_ELEVATION_KEYS},
};

constexpr std::array VECTOR2_CURVE_SETUPS = {
    Vector2CurveSetup{&DynamicDaySimManager::sky_saturation_by_elevation, 8, SKY_SATURATION_BY_ELEVATION_KEYS},
    Vector2CurveSetup{&DynamicDaySimManager::sky_value_by_elevation, 7, SKY_VALUE_BY_ELEVATION_KEYS},
};
}

DynamicDaySimManager::DynamicDaySimManager(engine::JobState& job, Park* new_park, bool upper_half, float lower_face_fraction, float new_latitude,
                                               float new_longitude)
    : skybox_computation(job, new_park, upper_half, lower_face_fraction) {
    park = new_park;
    latitude = static_cast<double>(engine::radians(new_latitude));
    longitude = static_cast<double>(new_longitude);
    for (auto const& setup : FLOAT_CURVE_SETUPS) {
        auto& curve = this->*setup.curve;
        curve = {};
        curve.keys.reserve(setup.reserved_keys);
        for (auto const& key : setup.keys) {
            curve.set_key(key.position, key.value);
        }
    }
    for (auto const& setup : VECTOR2_CURVE_SETUPS) {
        auto& curve = this->*setup.curve;
        curve = {};
        curve.keys.reserve(setup.reserved_keys);
        for (auto const& key : setup.keys) {
            curve.set_key(key.position, key.value);
        }
    }
    engine::register_tick_entity(this, true);
    fixed_time_of_day = 12.0f;
    std::tm local = {};
    local.tm_mday = 30;
    local.tm_mon = 5;
    local.tm_year = 108;
    julian_day = julian_day_from_time(std::mktime(&local));
}

void DynamicDaySimManager::set_date(DayAndTime const& date) {
    fixed_time_of_day = static_cast<float>(date.minute) / 60 + static_cast<float>(date.hour);
    std::tm local = {};
    local.tm_mday = date.day;
    local.tm_mon = date.month - 1;
    local.tm_year = 108;
    julian_day = julian_day_from_time(std::mktime(&local));
}

void DynamicDaySimManager::update_sun(float time_step) {
    auto const& configuration = *settings();
    auto julian = julian_day;
    float utc_offset = 0;
    bool daylight_saving = false;
    auto advance_time = true;
    auto settings_location = false;
    if (fixed_date_and_time) {
        time_of_day = fixed_time_of_day;
    } else {
        if (configuration.day_cycle_use_current_time || configuration.day_cycle_use_current_date) {
            std::tm local;
            engine::System::current_local_time(nullptr, &local, &utc_offset, &daylight_saving);
            if (configuration.day_cycle_use_current_time) {
                time_of_day =
                    (static_cast<float>(local.tm_sec) / 60 + static_cast<float>(local.tm_min)) / 60 + static_cast<float>(local.tm_hour);
            } else {
                utc_offset = 0;
                daylight_saving = false;
            }
            if (configuration.day_cycle_use_current_date) {
                julian = julian_day_from_time(std::mktime(&local));
            }
        }
        advance_time = !configuration.day_cycle_use_current_time;
        settings_location = true;
    }
    if (advance_time && time_step > 0 && configuration.day_cycle_length > 0) {
        time_of_day = std::fmod(time_step * 24 / configuration.day_cycle_length / 60 + time_of_day, 24.0f);
    }
    auto observer_latitude = latitude;
    auto observer_longitude = longitude;
    if (settings_location && configuration.day_cycle_custom_location) {
        observer_latitude = static_cast<double>(engine::radians(configuration.latitude));
        observer_longitude = static_cast<double>(configuration.longitude);
    }
    auto const local_hours = static_cast<double>(time_of_day) - (daylight_saving ? 1.0 : 0.0);
    auto const universal_time = local_hours - static_cast<double>(utc_offset);
    auto const days = julian + universal_time / 24.0 - J2000_JULIAN_DAY;
    auto const mean_longitude = std::fmod(days * 0.9856474 + 280.46, 360.0);
    auto const mean_anomaly = engine::radians(std::fmod(days * 0.9856003 + 357.528, 360.0));
    auto const ecliptic_longitude =
        engine::radians(std::sin(mean_anomaly + mean_anomaly) * 0.02 + (std::sin(mean_anomaly) * 1.915 + mean_longitude));
    auto const obliquity = engine::radians(days * -4e-07 + 23.439);
    auto const sine_obliquity = std::sin(obliquity);
    auto const cosine_obliquity = std::cos(obliquity);
    auto const sine_ecliptic = std::sin(ecliptic_longitude);
    auto const right_ascension = std::atan2(cosine_obliquity * sine_ecliptic, std::cos(ecliptic_longitude));
    auto const declination = std::asin(sine_obliquity * sine_ecliptic);
    auto const centuries = (julian - J2000_JULIAN_DAY) / 36525.0;
    auto const sidereal_degrees = (universal_time * 1.002738 + (centuries * 2400.05134 + 6.697373)) * 15.0;
    auto const local_sidereal_degrees = observer_longitude + sidereal_degrees;
    auto const local_sidereal_angle = engine::radians(local_sidereal_degrees);
    auto const hour_angle = local_sidereal_angle - right_ascension;
    auto const sine_latitude = std::sin(observer_latitude);
    auto const cosine_latitude = std::cos(observer_latitude);
    auto const sine_hour_angle = std::sin(hour_angle);
    auto const cosine_hour_angle = std::cos(hour_angle);
    auto const tangent_declination = std::tan(declination);
    sun_azimuth = static_cast<float>(
        std::atan2(sine_hour_angle, cosine_hour_angle * sine_latitude + cosine_latitude * -tangent_declination) + 3.141592653589793);
    sun_elevation = static_cast<float>(
        std::asin(std::cos(declination) * cosine_hour_angle * cosine_latitude + sine_latitude * std::sin(declination)));
}

void DynamicDaySimManager::play_begin() {
    time_of_day = fixed_time_of_day;
}

void DynamicDaySimManager::play_end() {
    time_of_day = fixed_time_of_day;
}

void DynamicDaySimManager::set_time_of_day(float hours) {
    if (time_of_day == hours) {
        return;
    }
    time_of_day = hours;
    update_sun(0);
}

namespace {
constexpr auto EARTH_RADIUS = 6371000.0;
constexpr auto HALF_PI = 1.5707963267948966;
constexpr auto FULL_PI = 3.141592653589793;
constexpr auto MINIMUM_DIRECTION_ELEVATION = 0.001f;

float transmittance(float elevation, float fog) {
    auto const observer_radius = static_cast<double>(750.0f) + EARTH_RADIUS;
    auto const zenith = static_cast<double>(elevation) + HALF_PI;
    auto const radius_ratio = EARTH_RADIUS / observer_radius;
    auto const refracted = std::asin(std::sin(zenith) * radius_ratio);
    auto const angle = (FULL_PI - zenith) - refracted;
    auto const squared_sum = observer_radius * observer_radius + EARTH_RADIUS * EARTH_RADIUS;
    auto const path = std::sqrt(observer_radius * (-2.0 * EARTH_RADIUS) * std::cos(angle) + squared_sum);
    auto const optical_depth = path * static_cast<double>(fog);
    auto const attenuation = std::exp(optical_depth * -optical_depth);
    return static_cast<float>(attenuation > 0 ? std::fmin(attenuation, 1.0) : 0.0);
}

float clamped_direction_elevation(float elevation) {
    return elevation > MINIMUM_DIRECTION_ELEVATION ? std::fmin(elevation, 1.5707964f) : MINIMUM_DIRECTION_ELEVATION;
}

engine::Vector3<float> light_direction(float elevation, float azimuth) {
    engine::Vector3<float> direction;
    engine::GraphTools::direction_from_angles(direction, clamped_direction_elevation(elevation), azimuth);
    return direction;
}
}

void DynamicDaySimManager::update_lights(engine::SunEntity* sun, engine::MoonEntity* moon, bool redraw) {
    update_sun(pending_time_step);
    pending_time_step = 0;
    lights[0].enabled = sun != nullptr;
    auto moon_dimming = 1.0f;
    if (sun != nullptr) {
        auto const elevation = sun_elevation;
        moon_dimming = moon_dimming_by_sun_elevation.evaluate(elevation);
        auto const fog = fog_density;
        auto const diffuse_value_by_fog = sun_diffuse_value_by_fog.evaluate(fog);
        auto const ambient_value_by_fog = sun_ambient_value_by_fog.evaluate(fog);
        auto const clear_sky = 1.0f - overcast_intensity;
        auto const horizon_distance = std::fabs(elevation) * 5.0f;
        auto const horizon_fade = horizon_distance > 0 ? 1.0f - std::fmin(horizon_distance, 1.0f) : 1.0f;
        auto const sun_size = sun->billboard_size;
        engine::Vector2<float> const glow_extent = {.x = (75.0f * horizon_fade + 2.0f) * sun_size, .y = (7.5f * horizon_fade + 2.0f) * sun_size};
        auto const sun_scale = clear_sky * transmittance(elevation, fog);
        auto const low_sun_fade = engine::unit_clamped(!(elevation < 0) ? elevation / -0.34906584f + 1.0f : elevation / 0.17453292f + 1.0f);
        sun->flare_intensity = sun_scale;
        sun->glow_intensity = engine::unit_clamped(sun_scale * low_sun_fade);
        sun->glow_extent = glow_extent;
        sun->apply_angles(elevation, sun_azimuth);
        auto& light = lights[0];
        light.diffuse.x = sun_diffuse_hue_by_elevation.evaluate(elevation);
        light.diffuse.y = sun_diffuse_saturation_by_elevation.evaluate(elevation);
        light.diffuse.z = sun_diffuse_value_by_elevation.evaluate(elevation);
        light.diffuse.y = light.diffuse.y * sun_diffuse_saturation_by_overcast.evaluate(overcast_intensity);
        light.diffuse.z = std::fmax(diffuse_value_by_fog * (light.diffuse.z * sun_diffuse_value_by_overcast.evaluate(overcast_intensity)), 0.0f);
        engine::hsv_to_rgb(light.diffuse);
        light.ambient.x = sun_ambient_hue_by_elevation.evaluate(elevation);
        light.ambient.y = sun_ambient_saturation_by_elevation.evaluate(elevation);
        light.ambient.z = sun_ambient_value_by_elevation.evaluate(elevation);
        light.ambient.y = light.ambient.y * sun_ambient_saturation_by_overcast.evaluate(overcast_intensity);
        light.ambient.z = std::fmax(ambient_value_by_fog * (light.ambient.z * sun_ambient_value_by_overcast.evaluate(overcast_intensity)), 0.0f);
        engine::hsv_to_rgb(light.ambient);
        light.source.direction = light_direction(sun_elevation, sun_azimuth);
    }
    lights[1].enabled = moon != nullptr;
    if (moon != nullptr) {
        auto const phase = moon->brightness;
        auto const doubled_phase = phase + phase;
        auto const phase_weight = doubled_phase > 1.0f ? 2.0f - doubled_phase : doubled_phase;
        auto const dusk_progress = static_cast<float>(1.0 - (static_cast<double>(sun_elevation) + 0.7853981633974483) / HALF_PI);
        auto const clear_sky = 1.0f - overcast_intensity;
        auto const night_strength = clear_sky * (dusk_progress * 15.0f);
        auto const elevation = moon->elevation;
        auto const fog = fog_density;
        moon->intensity = std::fmax(night_strength * transmittance(elevation, fog), 0.0f);
        auto const swing = (phase * 2.0f + -1.0f) * -1.5707964f;
        auto const azimuth = static_cast<float>(static_cast<double>(sun_azimuth) + FULL_PI + static_cast<double>(swing));
        moon->apply_angles(elevation, azimuth);
        auto& light = lights[1];
        auto const hue = moon_hue_by_elevation.evaluate(elevation);
        light.diffuse.x = hue;
        light.diffuse.y = moon_diffuse_saturation_by_elevation.evaluate(elevation);
        light.diffuse.z = phase_weight * moon_diffuse_value_by_elevation.evaluate(elevation);
        light.ambient.x = hue;
        light.ambient.y = moon_ambient_saturation_by_elevation.evaluate(elevation);
        light.ambient.z = phase_weight * moon_ambient_value_by_elevation.evaluate(elevation);
        engine::hsv_to_rgb(light.ambient);
        engine::hsv_to_rgb(light.diffuse);
        light.ambient.y = moon_dimming * light.ambient.y;
        light.ambient.z = moon_dimming * light.ambient.z;
        light.diffuse.x = light.diffuse.x * moon_dimming;
        light.diffuse.y = light.diffuse.y * moon_dimming;
        light.diffuse.z = light.diffuse.z * moon_dimming;
        light.ambient.x = light.ambient.x * moon_dimming;
        light.source.direction = light_direction(elevation, moon->azimuth);
    }
    auto const fog_ratio = engine::unit_clamped(fog_density / 0.05f);
    auto const fog_curve = engine::unit_clamped(std::pow(fog_ratio, 0.2f));
    auto const fog_blend = std::pow(fog_curve, 0.9f);
    auto const elevation = sun_elevation;
    engine::Vector3<float> color;
    color.x = sky_hue_by_elevation.evaluate(elevation);
    auto const saturation = sky_saturation_by_elevation.evaluate(elevation);
    auto const clear_blend = 1.0f - fog_blend;
    color.y = saturation.x * clear_blend + fog_blend * saturation.y;
    auto const value = sky_value_by_elevation.evaluate(elevation);
    color.z = value.x * clear_blend + fog_blend * value.y;
    auto const overcast = overcast_intensity;
    if (overcast > 0) {
        auto const hue_overcast = overcast_hue_by_elevation.evaluate(elevation);
        auto const saturation_overcast = overcast_saturation_by_elevation.evaluate(elevation);
        auto const value_overcast = overcast_value_by_elevation.evaluate(elevation);
        auto const clear_overcast = 1.0f - overcast;
        auto const kept_value = clear_overcast * color.z;
        auto const hue_part = hue_overcast * overcast;
        auto const saturation_part = saturation_overcast * overcast;
        auto const value_part = overcast * value_overcast;
        auto const kept_hue = color.x * clear_overcast;
        auto const kept_saturation = color.y * clear_overcast;
        color.x = hue_part + kept_hue;
        color.y = saturation_part + kept_saturation;
        color.z = kept_value + value_part;
    }
    color.z = sky_value_by_cloud_intensity.evaluate(cloud_intensity) * color.z;
    engine::hsv_to_rgb(color);
    color.x = engine::srgb_to_linear(color.x);
    color.y = engine::srgb_to_linear(color.y);
    color.z = engine::srgb_to_linear(color.z);
    auto fog_color = color;
    park->sky_color_fractions = color;
    float fog_input = 0;
    engine::Vector4<float> sky_color = {.x = color.x, .y = color.y, .z = color.z, .w = 0};
    if (!park->sky_fog(&fog_input, &sky_color)) {
        fog_input = 0;
        fog_color = {};
    }
    auto* const skybox = &skybox_computation;
    if (sun != nullptr) {
        skybox->update(redraw != 0, overcast_intensity, &sun->direction, &fog_color, fog_input);
    }
    auto const horizon_fade = skybox->horizon_fade.evaluate(1.5707964f);
    auto const blend = skybox_blend_by_elevation.evaluate(sun_elevation);
    skybox->fade = blend * static_cast<float>((1.0 - skybox->tint_amount) * static_cast<double>(horizon_fade));
}

void DynamicDaySimManager::tick_in_parallel(engine::TickEntityData const* data) {
    if (!data->paused && data->last_step) {
        pending_time_step = data->frame_time;
    }
}

void DynamicDaySimManager::prepare_render(engine::RendererContext* context) {
    skybox_computation.upload_faces(context);
}
}
