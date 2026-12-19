#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/entity.hpp"
#include "engine/pool_block_budget.hpp"
#include "engine/memory_pool.hpp"
#include "engine/texture_flag.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/simulation_step.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <random>

namespace engine {
struct FilePath;
struct JobState;
struct PoolBlockBudget;
struct Shader;
struct Texture;
struct TransparentBatch;
struct ViewState;
struct AxisAlignedBoundingBox;
}

namespace nolimits {
struct ParticleLighting;

struct RainParticle {
    engine::Vector3<float> position;
    engine::Vector3<float> velocity;
    engine::Vector3<float> ground_point;
    engine::Vector3<float> ground_normal;
    std::uint32_t color = 0;
    float base_streak_length = 0;
    float exposure = 0;
    bool ground_query_pending = false;
    bool has_ground = false;
    bool splashed = false;
    bool visible = false;
};

struct RainSplash {
    engine::Vector3<float> position;
    engine::Vector3<float> normal;
    engine::Vector3<float> first_axis;
    engine::Vector3<float> second_axis;
    float life = 0;
    float scale = 0;
};

struct RainParticleBounds {
    engine::AxisAlignedBoundingBox box;
    engine::Vector3<float> minimum;
    engine::Vector3<float> maximum;
};

struct DirectionEntry {
    float sine = 0;
    float cosine = 0;
};

struct RainParticleSystem : engine::Entity {
    static constexpr std::int32_t MAXIMUM_PARTICLE_COUNT = 22000;
    static constexpr std::int32_t SPLASH_CAPACITY = 1000;
    static constexpr std::size_t RANDOM_ENGINE_COUNT = 16;
    static constexpr std::size_t DIRECTION_COUNT = 64;

    explicit RainParticleSystem(bool snow_particles);
    ~RainParticleSystem() override;
    void play_begin() override;
    void tick(engine::TickEntityData const* data) override;
    void play_end() override;

    double elapsed_time = 0;
    float intensity = 0;
    float particle_size = 0;
    float streak_length_per_speed = 0;
    float streak_length_spread = 0;
    float streak_length_minimum = 0;
    float maximum_streak_length = 0;
    float fall_speed = 0;
    float wind_spread_base = 0;
    float wind_spread_per_speed = 0;
    float near_distance = 0;
    float box_half_extent = 0;
    float wind_factor = 0;
    float splash_life = 0;
    float inverse_splash_life = 0;
    float first_splash_birth_size = 0;
    float first_splash_end_size = 0;
    float second_splash_birth_size = 0;
    float second_splash_end_size = 0;
    std::int32_t particle_count = 0;
    engine::Vector3<float> wind_velocity;
    float wind_intensity = 0;
    float spawn_extent = 0;
    float collision_ray_length = 0;
    std::uint8_t particle_alpha = 0;
    std::uint8_t particle_brightness = 0;
    bool snow = false;
    bool rain = false;
    std::array<DirectionEntry, DIRECTION_COUNT> directions;
    std::int32_t splash_start = 0;
    std::int32_t splash_count = 0;
    std::int32_t splash_capacity = SPLASH_CAPACITY;
    std::shared_ptr<RCSound> sound;
    std::shared_ptr<engine::Shader> particle_shader;
    std::shared_ptr<engine::Shader> streak_shader;
    std::shared_ptr<engine::Shader> splash_shader;
    engine::PoolBlockBudget particle_budget{};
    engine::PoolBlockBudget first_splash_budget{};
    engine::PoolBlockBudget second_splash_budget{};
    std::array<RainParticle, MAXIMUM_PARTICLE_COUNT> particles;
    std::array<RainSplash, SPLASH_CAPACITY> splashes;
    std::array<std::mt19937, RANDOM_ENGINE_COUNT> random_engines;

    void set_wind(float azimuth, float speed, float intensity_of_wind);
    void set_intensity(float new_intensity);
    void spawn_splash(RainParticle const* particle);
    void render(engine::ViewState* view_state, engine::Vector3<float> const* camera_velocity, ParticleLighting* helper);
    void render_particles(engine::ViewState* view_state, engine::Vector3<float> const* camera_velocity, ParticleLighting* helper,
                          RainParticleBounds const* bounds);
    void render_first_splash_pass(engine::ViewState* view_state, ParticleLighting* helper);
    void render_second_splash_pass(engine::ViewState* view_state, ParticleLighting* helper);
    void update_particle_grounds(engine::ViewState* view_state, ParticleLighting* helper, RainParticleBounds const* bounds);
    void clear_particles();

private:
    static engine::TransparentBatch* acquire_quad_batch(engine::TransparentBatch* batch, engine::PoolBlockBudget* budget, engine::Shader const* shader);
    static void write_quad(engine::TransparentBatch* batch, std::uint32_t color, std::array<engine::Vector3<float>, 4> const& corners,
                           std::array<engine::Vector2<float>, 4> const& coordinates);
    static bool outside_planes(engine::ViewState const* view_state, engine::Vector3<float> const& point, float near_distance, float radius);
    std::int32_t wrapped_splash_slot(std::int32_t index) const;
    std::int32_t wrapped_splash_index(std::int32_t index) const;
    static float choose(bool snow, float snow_value, float rain_value);
    static std::shared_ptr<engine::Shader> create_particle_shader(engine::JobState& job, std::shared_ptr<engine::Texture> const& texture, char const* shader_core);
    static std::shared_ptr<engine::Texture> load_weather_texture(engine::JobState& job, engine::FilePath const& path, engine::TextureFlag texture_flags);
};
}
