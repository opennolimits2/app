#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/sound_layer.hpp"
#include "engine/vector.hpp"
#include "nolimits/day_sim_light.hpp"
#include "nolimits/rain_particle_system.hpp"
#include "nolimits/simulation_step.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {

struct DynamicDraw;
struct Shader;
struct RendererContext;
struct Texture;

}

namespace nolimits {

enum class LightningState {
    idle,
    flash_pending,
    thunder_pending,
    thunder_played,
};


float fog_density_from_intensity(float intensity);
double fog_slider_value(double density);
double fog_density_from_slider_value(double slider);

float fog_intensity_from_density(float density);

double wind_speed_from_beaufort(double beaufort);

double beaufort_from_wind_speed(double speed);

struct WeatherManager : engine::Entity {
    WeatherManager();
    ~WeatherManager() override;
    void play_begin() override;
    void tick(engine::TickEntityData const* data) override;
    void play_end() override;

    DaySimLight lightning;
    engine::IntrusivePointer<RainParticleSystem> rain_particles;
    engine::IntrusivePointer<RainParticleSystem> snow_particles;
    std::shared_ptr<engine::Shader> flash_shader;
    std::shared_ptr<engine::Shader> lightning_shader;
    float fog_intensity = 0;
    float current_fog_intensity = 0;
    float wind_intensity = 0;
    float wind_azimuth = 0;
    float current_wind_intensity = 0;
    float rain_intensity = 0;
    float current_rain_intensity = 0;
    float snow_intensity = 0;
    float current_snow_intensity = 0;
    float overcast_intensity = 0;
    float current_overcast_intensity = 0;
    float cloud_intensity = 0;
    float current_cloud_intensity = 0;
    float dynamic_cloud_coverage = 0;
    float thunder_intensity = 0;
    float current_thunder_intensity = 0;
    LightningState lightning_state = LightningState::idle;
    std::int8_t thunder_sound_index = 0;
    std::int8_t previous_thunder_sound_index = 0;
    std::array<engine::IntrusivePointer<engine::SoundPlayHandle>, 6> thunder_sounds;
    float lightning_azimuth = 0;
    float lightning_countdown = 0;
    float thunder_volume = 0;
    float lightning_distance = 0;
    float flash_time = 0;
    bool lightning_flipped = false;
    std::int8_t flash_variant = 0;
    std::array<std::shared_ptr<engine::Texture>, 3> lightning_textures;

    void set_fog_intensity(float intensity);
    void set_wind_intensity(float intensity);
    void set_rain_intensity(float intensity);
    void set_snow_intensity(float intensity);
    void set_overcast_intensity(float intensity);
    void set_cloud_intensity(float intensity);
    void set_thunder_intensity(float intensity);
    void set_fog_density_immediately(float density);
    void set_wind_immediately(float azimuth, float speed);
    void set_rain_intensity_immediately(float intensity);
    void set_snow_intensity_immediately(float intensity);
    void set_overcast_intensity_immediately(float intensity);
    void set_cloud_intensity_immediately(float intensity);
    void set_thunder_intensity_immediately(float intensity);
    float current_wind_speed() const;
    void update_lightning(float time_step);
    void update_particle_systems();
    void play_thunder(float volume);
    void stop_thunder_sounds_except(std::int32_t kept_index);
    void render_precipitation(ParticleLighting* helper, engine::ViewState* view_state, engine::Vector3<float> const* camera_velocity);
    void render_weather_effects(engine::RendererContext* context, engine::ViewState* view_state);
    void render_lightning(engine::RendererContext* context, engine::ViewState* view_state);
    void draw_flash_face(float intensity, engine::DynamicDraw* draw, engine::Vector3<float> const* direction, engine::Vector3<float> const* camera, float column_x,
                         float row_x, float plane_x, float column_y, float row_y, float plane_y, float column_z, float row_z, float plane_z) const;
    void create_flash_shader();
    void create_lightning_shader();
};

}
