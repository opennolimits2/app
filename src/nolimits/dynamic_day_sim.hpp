#pragma once

#include "engine/entity.hpp"
#include "engine/float_curve.hpp"
#include "engine/vector.hpp"
#include "engine/vector2_curve.hpp"
#include "nolimits/day_sim_light.hpp"
#include "nolimits/dynamic_skybox_computation.hpp"
#include "nolimits/sky_model.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <ctime>

namespace engine {
struct MoonEntity;
struct SunEntity;
}

namespace nolimits {
struct DynamicSkyboxComputation;
struct Park;

struct DayAndTime {
    std::uint8_t month = 0;
    std::uint8_t day = 0;
    std::uint8_t hour = 0;
    std::uint8_t minute = 0;
};

struct DynamicDaySimManager : engine::Entity {
    DynamicDaySimManager(engine::JobState& job, Park* new_park, bool upper_half, float lower_face_fraction, float new_latitude, float new_longitude);
    ~DynamicDaySimManager() override;
    void play_begin() override;
    void tick_in_parallel(engine::TickEntityData const* data) override;
    void play_end() override;

    DynamicSkyboxComputation skybox_computation;
    std::array<DaySimLight, 2> lights;
    Park* park = nullptr;
    float time_of_day = 0;
    float sun_elevation = 0;
    float sun_azimuth = 0;
    float pending_time_step = 0;
    double julian_day = 0;
    double latitude = 0;
    double longitude = 0;
    float fixed_time_of_day = 0;
    float overcast_intensity = 0;
    float cloud_intensity = 0;
    float fog_density = 0;
    engine::FloatCurve sky_hue_by_elevation;
    engine::Vector2Curve sky_saturation_by_elevation;
    engine::Vector2Curve sky_value_by_elevation;
    engine::FloatCurve overcast_hue_by_elevation;
    engine::FloatCurve overcast_saturation_by_elevation;
    engine::FloatCurve overcast_value_by_elevation;
    engine::FloatCurve sun_diffuse_hue_by_elevation;
    engine::FloatCurve sun_diffuse_saturation_by_elevation;
    engine::FloatCurve sun_diffuse_value_by_elevation;
    engine::FloatCurve sun_ambient_hue_by_elevation;
    engine::FloatCurve sun_ambient_saturation_by_elevation;
    engine::FloatCurve sun_ambient_value_by_elevation;
    engine::FloatCurve moon_diffuse_value_by_elevation;
    engine::FloatCurve moon_hue_by_elevation;
    engine::FloatCurve moon_diffuse_saturation_by_elevation;
    engine::FloatCurve moon_ambient_value_by_elevation;
    engine::FloatCurve moon_ambient_saturation_by_elevation;
    engine::FloatCurve moon_dimming_by_sun_elevation;
    engine::FloatCurve skybox_blend_by_elevation;
    engine::FloatCurve sky_value_by_cloud_intensity;
    engine::FloatCurve sun_diffuse_value_by_fog;
    engine::FloatCurve sun_ambient_value_by_fog;
    engine::FloatCurve sun_diffuse_saturation_by_overcast;
    engine::FloatCurve sun_diffuse_value_by_overcast;
    engine::FloatCurve sun_ambient_saturation_by_overcast;
    engine::FloatCurve sun_ambient_value_by_overcast;
    bool fixed_date_and_time = false;

    void set_date(DayAndTime const& date);
    void update_sun(float time_step);
    void set_time_of_day(float hours);
    void update_lights(engine::SunEntity* sun, engine::MoonEntity* moon, bool redraw);
    void prepare_render(engine::RendererContext* context);
};
}
