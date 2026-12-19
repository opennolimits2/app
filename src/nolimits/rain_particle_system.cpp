#include "nolimits/rain_particle_system.hpp"

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/clip_planes.hpp"
#include "engine/engine.hpp"
#include "engine/entity.hpp"
#include "engine/file_path.hpp"
#include "engine/inverse_square_root.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/pool_block_budget.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/ray.hpp"
#include "engine/ray_intersection.hpp"
#include "engine/render_submission.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shader_program.hpp"
#include "engine/system.hpp"
#include "engine/tick_entity_data.hpp"
#include "engine/transparent_batch.hpp"
#include "engine/unit_interval.hpp"
#include "engine/value_noise.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "nolimits/foot_step_sound_loading.hpp"
#include "nolimits/main.hpp"
#include "nolimits/particle_lighting.hpp"
#include "nolimits/rc_sound_layer.hpp"
#include "nolimits/renderer_objects.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <random>
#include <utility>

namespace nolimits {

std::int32_t RainParticleSystem::wrapped_splash_index(std::int32_t index) const {
    return index < splash_capacity ? index : index - splash_capacity;
}

void RainParticleSystem::set_wind(float azimuth, float speed, float intensity_of_wind) {
    auto const angle = engine::radians(azimuth);
    auto const scaled = wind_factor * speed;
    auto const limit = std::fabs(fall_speed);
    auto const limited = scaled < limit ? scaled : limit;
    auto const magnitude = scaled > 0 ? limited : 0.0f;
    auto const opposite = -magnitude;
    wind_velocity.x = std::sin(angle) * opposite;
    wind_velocity.z = std::cos(angle) * magnitude;
    wind_intensity = intensity_of_wind;
}

void RainParticleSystem::set_intensity(float new_intensity) {
    auto const clamped = engine::clamp_to_unit_interval(new_intensity);
    if (clamped == intensity) {
        return;
    }
    intensity = clamped;
    if (sound != nullptr) {
        sound->set_volume_and_playback(std::pow(clamped, 0.5f));
    }
    auto const previous_count = particle_count;
    auto const count = std::max(std::min(static_cast<std::int32_t>(clamped * 22000.0f), MAXIMUM_PARTICLE_COUNT), 0);
    particle_count = count;
    for (auto index = previous_count; index < count; ++index) {
        particles[static_cast<std::size_t>(index)].position.y = std::numeric_limits<float>::lowest();
    }
}

void RainParticleSystem::tick(engine::TickEntityData const* data) {
    if (data->paused || !data->last_step) {
        return;
    }
    auto const time_step = data->frame_time;
    elapsed_time += static_cast<double>(time_step);
    auto const count = static_cast<std::int64_t>(particle_count);
    for (std::int64_t index = 0; index != count; ++index) {
        auto& particle = particles[static_cast<std::size_t>(index)];
        auto const moved = particle.velocity * time_step;
        particle.position = moved + particle.position;
        if (!particle.has_ground || particle.splashed) {
            continue;
        }
        if (particle.position.y < particle.ground_point.y) {
            particle.splashed = true;
            spawn_splash(&particle);
        }
    }
    auto const living = splash_count;
    auto const start = splash_start;
    auto const end = start + living;
    auto newest = end + (end > splash_capacity ? -(splash_capacity + 1) : -1);
    if (living < 1) {
        return;
    }
    for (std::int32_t kept = 0; kept != living; ++kept, --newest) {
        auto& splash = splashes[static_cast<std::size_t>(newest < 0 ? newest + splash_capacity : newest)];
        splash.life = splash.life - time_step;
        if (splash.life <= 0) {
            splash_start = wrapped_splash_index(living - kept + start);
            splash_count = kept;
            return;
        }
    }
}

void RainParticleSystem::spawn_splash(RainParticle const* particle) {
    auto const count = splash_count;
    if (count == splash_capacity || !(particle->ground_normal.y > 0.4f)) {
        return;
    }
    splash_count = count + 1;
    auto& splash = splashes[static_cast<std::size_t>(wrapped_splash_index(splash_start + count))];
    splash.life = splash_life;
    auto const fraction = static_cast<float>(static_cast<double>(random_engines[0]()) / 4294967295.0);
    splash.scale = fraction * 0.5f + 0.5f;
    auto const offset = particle->ground_normal * 0.005f;
    splash.position = offset + particle->ground_point;
    splash.normal = particle->ground_normal;
    engine::Vector3<float> tangent;
    engine::perpendicular(particle->ground_normal, true, tangent);
    engine::Vector3<float> bitangent;
    engine::cross_dispatched(particle->ground_normal, tangent, bitangent);
    splash.first_axis = tangent + bitangent;
    splash.second_axis = tangent - bitangent;
}

void RainParticleSystem::play_begin() {
    if (sound == nullptr) {
        return;
    }
    sound->set_volume_and_playback(std::pow(intensity, 0.5f));
}

void RainParticleSystem::play_end() {
    if (sound == nullptr) {
        return;
    }
    sound->stop_immediately();
    sound->set_volume(0);
}

namespace {
constexpr auto particle_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                  engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                  engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                                  engine::ShaderProgramOption::linear_shading;
constexpr auto particle_shader_flags = engine::ShaderFlag::screen_space | engine::ShaderFlag::screen_space_sorting;
constexpr engine::TextureFlag drop_texture_flags = engine::TextureFlag::srgb_scaling | engine::TextureFlag::no_resize | engine::TextureFlag::no_compress |
                                                   engine::clamped_texture_flags | engine::TextureFlag::mipmaps;
constexpr engine::TextureFlag plain_texture_flags = engine::TextureFlag::srgb_scaling | engine::clamped_texture_flags | engine::TextureFlag::mipmaps;

}

float RainParticleSystem::choose(bool snow, float snow_value, float rain_value) {
    return snow ? snow_value : rain_value;
}

std::shared_ptr<engine::Shader> RainParticleSystem::create_particle_shader(engine::JobState& job, std::shared_ptr<engine::Texture> const& texture, char const* shader_core) {
    auto const created = engine::Material::create();
    auto program = engine::make_shader_program();
    program->options |= particle_options;
    program->render_path = engine::RenderPath::forward;
    program->set_color_from_vertex();
    program->set_alpha_from_vertex();
    program->set_fade();
    program->sort_order = engine::SortOrder::sort;
    auto* const unit = program->tex_unit(0);
    auto texture_copy = texture;
    auto const handle = created->add_extra_texture(std::move(texture_copy));
    unit->set_texture_handle(static_cast<std::int32_t>(handle));
    unit->set_tc_gen_base();
    program->shader_core.assign(shader_core);
    created->set_shader_program(program);
    engine::FilePath const directory;
    auto flags = particle_shader_flags;
    return engine::create_material_shader(job, created.get(), directory, nullptr, &flags, 0);
}

std::shared_ptr<engine::Texture> RainParticleSystem::load_weather_texture(engine::JobState& job, engine::FilePath const& path, engine::TextureFlag texture_flags) {
    auto flags = texture_flags;
    return engine::load_texture(job, path, engine::PixelFormat::rgba8, &flags, nullptr);
}

void RainParticleSystem::clear_particles() {
    for (auto& particle : particles) {
        particle.position = {.x = 0.0f, .y = -1.0f, .z = 0.0f};
        particle.velocity = {};
        particle.ground_point = {};
        particle.ground_normal = {};
        particle.base_streak_length = 0;
        particle.exposure = 0;
        particle.ground_query_pending = false;
        particle.has_ground = false;
        particle.splashed = false;
        particle.visible = false;
    }
}

RainParticleSystem::~RainParticleSystem() {
    engine::unregister_tick_entity(this);
}

RainParticleSystem::RainParticleSystem(bool snow_particles) {
    snow = snow_particles;
    for (std::uint64_t index = 0; index < DIRECTION_COUNT; ++index) {
        auto const angle = static_cast<double>(index) * engine::radians(360.0) / 63.0;
        directions[index] = {.sine = static_cast<float>(std::sin(angle)), .cosine = static_cast<float>(std::cos(angle))};
    }
    clear_particles();
    for (auto& splash : splashes) {
        splash = {};
    }
    engine::JobState job;
    std::mt19937 seed_engine(static_cast<std::uint32_t>(engine::System::milliseconds()));
    for (auto& random_engine : random_engines) {
        random_engine.seed(seed_engine());
    }
    std::shared_ptr<engine::Texture> particle_texture;
    std::shared_ptr<engine::Texture> streak_texture;
    std::shared_ptr<engine::Texture> splash_texture;
    intensity = -1.0f;
    splash_start = 0;
    splash_count = 0;
    auto const is_snow = snow_particles;
    particle_size = choose(is_snow, 0.015f, 0.0048f);
    streak_length_per_speed = choose(is_snow, 0.003f, 0.017f);
    streak_length_spread = choose(is_snow, 0.0f, 0.2f);
    streak_length_minimum = choose(is_snow, 0.03f, 0.0072f);
    maximum_streak_length = 0.3f;
    fall_speed = is_snow ? -1.0f : -12.0f;
    wind_spread_base = choose(is_snow, 0.15f, 0.8f);
    wind_spread_per_speed = choose(is_snow, 0.1f, 0.3f);
    near_distance = 1.0f;
    box_half_extent = is_snow ? 11.0f : 12.0f;
    wind_factor = choose(is_snow, 0.1f, 0.6f);
    rain = !is_snow;
    first_splash_birth_size = choose(is_snow, 0.019499999f, 0.01f);
    first_splash_end_size = choose(is_snow, 0.024f, 0.08f);
    second_splash_birth_size = choose(is_snow, 0.0f, 0.02f);
    second_splash_end_size = choose(is_snow, 0.0f, 0.14f);
    particle_alpha = is_snow ? 180 : 150;
    particle_brightness = is_snow ? 180 : 33;
    splash_capacity = is_snow ? SPLASH_CAPACITY : 400;
    auto const extent = is_snow ? 22.0f : 24.0f;
    spawn_extent = extent;
    collision_ray_length =static_cast<float>(static_cast<double>(extent + 500.0f) * 0x1.6a09e667f3bcdp0);
    splash_life = is_snow ? 6.0f : 0.22f;
    inverse_splash_life = 1.0f / splash_life;
    particle_count = 0;
    wind_velocity = {.x = 0.0f, .y = fall_speed, .z = 0.0f};
    wind_intensity = 0;
    if (is_snow) {
        engine::FilePath const path("base:data/textures/weather/snowflake1.png");
        particle_texture = load_weather_texture(job, path, plain_texture_flags);
        streak_texture = particle_texture;
    } else {
        {
            engine::FilePath const path("base:data/textures/weather/raindrop5.png");
            particle_texture = load_weather_texture(job, path, drop_texture_flags);
        }
        {
            engine::FilePath const path("base:data/textures/weather/regen2.tga");
            streak_texture = load_weather_texture(job, path, plain_texture_flags);
        }
        {
            engine::FilePath const path("base:data/textures/weather/watersplash.png");
            splash_texture = load_weather_texture(job, path, plain_texture_flags);
        }
    }
    if (particle_texture != nullptr) {
        particle_shader = create_particle_shader(job, particle_texture, is_snow ? "result = mul(color, tex0);" : "tmp0 = mad(0.6, tex0, 0.4); result.rgb = mul(color, tmp0); result.a = mul(color, tex0);");
    }
    if (streak_texture != nullptr) {
        streak_shader = create_particle_shader(job, streak_texture, "result = mul(color, tex0);");
    }
    if (splash_texture != nullptr) {
        splash_shader = create_particle_shader(job, splash_texture, "result = mul(color, tex0);");
    }
    if (!is_snow) {
        engine::FilePath const path("base:data/sounds/environment/heavyrain.wav");
        RCSoundOption const options{};
        sound =RCSoundLayer::instance()->load_sound(&job, &path, &options, 1.0f, 1.0f, 1.0f);
        if (auto* const rain_sound = sound.get(); rain_sound != nullptr) {
            if (!rain_sound->relative) {
                rain_sound->relative = true;
                rain_sound->mark_changed(SoundChange::relative);
            }
            rain_sound->set_volume(0.0f);
            if (rain_sound->environment_mode != EnvironmentMode::reverberant) {
                rain_sound->environment_mode = EnvironmentMode::reverberant;
                rain_sound->mark_changed(SoundChange::environment_mode);
            }
        }
    }
    set_intensity(0.0f);
    engine::register_tick_entity(this, false);
}

namespace {
constexpr std::uint32_t QUAD_BYTES = 0x60;

constexpr std::int32_t MAXIMUM_CHUNK = 200;

constexpr float GROUND_RAY_OFFSET = -500.0f;

constexpr std::uint32_t alpha_mask = 0xff;

constexpr engine::Vector2<float> LOWER_LEFT = {.x = 0.0f, .y = 0.0f};

constexpr engine::Vector2<float> LOWER_RIGHT = {.x = 1.0f, .y = 0.0f};

constexpr engine::Vector2<float> UPPER_RIGHT = {.x = 1.0f, .y = 1.0f};

constexpr engine::Vector2<float> UPPER_LEFT = {.x = 0.0f, .y = 1.0f};
}

engine::TransparentBatch* RainParticleSystem::acquire_quad_batch(engine::TransparentBatch* batch, engine::PoolBlockBudget* budget, engine::Shader const* shader) {
    if (batch != nullptr && batch->used_bytes + QUAD_BYTES <= batch->capacity) {
        return batch;
    }
    if (batch != nullptr) {
        engine::submit_pool_block(batch, budget);
    }
    auto* const fresh = budget->allocate_pool_block(QUAD_BYTES);
    fresh->shader = shader;
    fresh->flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::packed_color | engine::DynamicVertexFlag::first_texcoord_two |
                   engine::DynamicVertexFlag::sorted_by_state;
    fresh->vertex_stride = static_cast<std::uint32_t>(sizeof(engine::TransparentBatchVertex));
    fresh->item_count = 0;
    fresh->used_bytes = 0;
    return fresh;
}

namespace {
engine::TransparentBatchVertex* quad_vertices(engine::TransparentBatch* batch) {
    return batch->next_vertices<engine::TransparentBatchVertex>();
}

void finish_quad(engine::TransparentBatch* batch) {
    batch->item_count = batch->item_count + 1;
    batch->used_bytes = batch->used_bytes + QUAD_BYTES;
}
}

void RainParticleSystem::write_quad(engine::TransparentBatch* batch, std::uint32_t color, std::array<engine::Vector3<float>, 4> const& corners,
                                      std::array<engine::Vector2<float>, 4> const& coordinates) {
    auto* const vertices = quad_vertices(batch);
    for (std::size_t index = 0; index < corners.size(); ++index) {
        vertices[index] = {.position = corners[index], .color = color, .texture_coordinate = coordinates[index]};
    }
    finish_quad(batch);
}

bool RainParticleSystem::outside_planes(engine::ViewState const* view_state, engine::Vector3<float> const& point, float near_distance, float radius) {
    auto const& planes = view_state->clip_planes.planes;
    if (engine::plane_distance_stepwise(planes[0], point) < near_distance) {
        return true;
    }
    auto const negative_radius = -radius;
    if (engine::plane_distance_stepwise(planes[2], point) < negative_radius) {
        return true;
    }
    if (engine::plane_distance_stepwise(planes[1], point) < negative_radius) {
        return true;
    }
    if (engine::plane_distance_stepwise(planes[3], point) < negative_radius) {
        return true;
    }
    return engine::plane_distance_stepwise(planes[4], point) < negative_radius;
}

std::int32_t RainParticleSystem::wrapped_splash_slot(std::int32_t index) const {
    return index < splash_capacity ? index : index - splash_capacity;
}

void RainParticleSystem::render(engine::ViewState* view_state, engine::Vector3<float> const* camera_velocity, ParticleLighting* helper) {
    if (particle_count <= 0 && splash_count < 1) {
        return;
    }
    auto const& camera = view_state->camera_position;
    RainParticleBounds bounds;
    bounds.minimum = {.x = camera.x - box_half_extent, .y = camera.y - box_half_extent, .z = camera.z - box_half_extent};
    bounds.maximum = {.x = camera.x + box_half_extent, .y = box_half_extent + camera.y, .z = box_half_extent + camera.z};
    bounds.box.set_from_minimum_and_maximum(bounds.minimum, bounds.maximum);
    helper->queue_bounds(view_state, &bounds.box);
    render_particles(view_state, camera_velocity, helper, &bounds);
    render_first_splash_pass(view_state, helper);
    render_second_splash_pass(view_state, helper);
}

void RainParticleSystem::update_particle_grounds(engine::ViewState* view_state, ParticleLighting* helper,
                                                   RainParticleBounds const* bounds) {
    auto const count = particle_count;
    auto const thread_count = std::min(engine::parallel_worker_count + 1, static_cast<std::int32_t>(RANDOM_ENGINE_COUNT));
    auto const thread_share = static_cast<float>(count) / static_cast<float>(thread_count);
    auto const share = static_cast<std::int32_t>(std::ceil(thread_share));
    auto const limited_share = share < MAXIMUM_CHUNK ? share : MAXIMUM_CHUNK;
    auto const chunk = limited_share > 1 ? limited_share : 1;
    engine::ParallelOptions const options = {.thread_count = thread_count, .priority = engine::parallel_priority()};
    auto const body = [this, view_state, bounds, helper](std::int32_t begin, std::int32_t end) {
        engine::RayIntersection ray(std::numeric_limits<float>::max());
        ray.trace_flags = engine::SceneQueryMode::skip_non_solid | engine::SceneQueryMode::alpha_test_non_solid;
        auto const thread_index = static_cast<std::size_t>(engine::parallel_thread_index());
        ASSERT(thread_index < RANDOM_ENGINE_COUNT);
        auto& random_engine = random_engines[thread_index];
        auto const next_fraction = [&random_engine] { return static_cast<float>(static_cast<double>(random_engine()) / 4294967295.0); };
        for (auto index = begin; index != end; ++index) {
            auto& particle = particles[static_cast<std::size_t>(index)];
            particle.visible = false;
            auto const& minimum = bounds->minimum;
            auto const& maximum = bounds->maximum;
            auto const& current = particle.position;
            auto const outside_box = current.x < minimum.x || current.x > maximum.x || current.y < minimum.y || current.y > maximum.y ||
                                     current.z < minimum.z || current.z > maximum.z;
            if (outside_box) {
                particle.position.x = spawn_extent * next_fraction() + minimum.x;
                particle.position.y = spawn_extent * next_fraction() + minimum.y;
                particle.position.z = spawn_extent * next_fraction() + minimum.z;
                auto const noise_scale = 0.13333334f;
                auto const time_scale = static_cast<double>(0.1f);
                auto const first_gust = engine::value_noise_3d(particle.position.x * noise_scale, static_cast<float>(elapsed_time * time_scale),
                                                               particle.position.z * noise_scale);
                auto const second_gust = engine::value_noise_3d(particle.position.z * -noise_scale,
                                                                static_cast<float>((elapsed_time + 0.31901466751098634) * time_scale),
                                                                particle.position.x * noise_scale);
                particle.velocity.x = first_gust * 3.0f + wind_velocity.x;
                particle.velocity.y = wind_velocity.y;
                particle.velocity.z = second_gust * 3.0f + wind_velocity.z;
                particle.base_streak_length = next_fraction() * streak_length_spread + streak_length_minimum;
                auto exposure_fraction = next_fraction();
                exposure_fraction = exposure_fraction * exposure_fraction;
                exposure_fraction = exposure_fraction * exposure_fraction;
                exposure_fraction = exposure_fraction * exposure_fraction;
                exposure_fraction = exposure_fraction * exposure_fraction;
                particle.exposure = exposure_fraction * 3.0f;
                particle.splashed = false;
                particle.ground_query_pending = true;
                particle.has_ground = false;
            } else if (particle.splashed) {
                continue;
            }
            if (outside_planes(view_state, particle.position, near_distance, maximum_streak_length)) {
                continue;
            }
            if (particle.ground_query_pending) {
                particle.ground_query_pending = false;
                auto const& velocity = particle.velocity;
                auto velocity_squared = velocity.y * velocity.y;
                velocity_squared = velocity.x * velocity.x + velocity_squared;
                velocity_squared = velocity.z * velocity.z + velocity_squared;
                auto const inverse_length = engine::fast_inverse_square_root(velocity_squared);
                engine::Vector3<float> const direction = {.x = velocity.x * inverse_length, .y = velocity.y * inverse_length, .z = velocity.z * inverse_length};
                auto const offset_x = direction.x * GROUND_RAY_OFFSET;
                auto const offset_y = direction.y * GROUND_RAY_OFFSET;
                auto const offset_z = direction.z * GROUND_RAY_OFFSET;
                engine::Vector3<float> const origin = {.x = particle.position.x + offset_x, .y = particle.position.y + offset_y, .z = particle.position.z + offset_z};
                ray.distance = collision_ray_length;
                engine::Ray const ground_ray = {.origin = origin, .direction = direction};
                auto const hit = engine::intersect_scene(&ray, &ground_ray);
                particle.has_ground = hit;
                if (hit) {
                    particle.ground_point = ray.hit_position;
                    particle.ground_normal = ray.hit_plane.normal;
                    if (particle.position.y < particle.ground_point.y) {
                        particle.splashed = true;
                        continue;
                    }
                }
            }
            particle.color = helper->lit_color(&particle.position, particle.exposure, particle_brightness);
            particle.visible = true;
        }
    };
    options.parallel_for_chunked(0, count, chunk, body);
}

void RainParticleSystem::render_particles(engine::ViewState* view_state, engine::Vector3<float> const* camera_velocity, ParticleLighting* helper,
                                            RainParticleBounds const* bounds) {
    if (particle_shader == nullptr) {
        return;
    }
    update_particle_grounds(view_state, helper, bounds);
    auto* const shader = particle_shader.get();
    auto* const budget = &particle_budget;
    budget->expected_bytes = budget->used_bytes;
    budget->used_bytes = 0;
    engine::TransparentBatch* batch = nullptr;
    if (rain) {
        auto const forward_x = view_state->camera.rows[0][2];
        auto const forward_y = view_state->camera.rows[1][2];
        auto const forward_z = view_state->camera.rows[2][2];
        engine::Vector3<float> const axis = {.x = forward_x * particle_size, .y = forward_y * particle_size, .z = forward_z * particle_size};
        auto const count = static_cast<std::int64_t>(particle_count);
        for (std::int64_t index = 0; index != count; ++index) {
            auto const& particle = particles[static_cast<std::size_t>(index)];
            if (!particle.visible) {
                continue;
            }
            auto const relative_x = particle.velocity.x - camera_velocity->x;
            auto const relative_y = particle.velocity.y - camera_velocity->y;
            auto const relative_z = particle.velocity.z - camera_velocity->z;
            auto length_squared = relative_y * relative_y;
            length_squared = relative_x * relative_x + length_squared;
            length_squared = relative_z * relative_z + length_squared;
            auto length = std::sqrt(length_squared);
            engine::Vector3<float> direction;
            if (!(length < 0x1p-22f)) {
                auto const reciprocal = 1.0f / length;
                direction.x = relative_x * reciprocal;
                direction.y = relative_y * reciprocal;
                direction.z = relative_z * reciprocal;
            } else {
                length = 0.0f;
            }
            auto const color = particle.color;
            auto streak_length = length * streak_length_per_speed + particle.base_streak_length;
            streak_length = streak_length > maximum_streak_length ? maximum_streak_length : streak_length;
            auto const& position = particle.position;
            engine::Vector3<float> const to_camera = {.x = view_state->camera_position.x - position.x,
                                                    .y = view_state->camera_position.y - position.y,
                                                    .z = view_state->camera_position.z - position.z};
            engine::Vector3<float> first_cross;
            engine::cross_dispatched(direction, to_camera, first_cross);
            engine::Vector3<float> second_cross;
            engine::cross_dispatched(axis, first_cross, second_cross);
            auto cross_squared = second_cross.y * second_cross.y;
            cross_squared = second_cross.x * second_cross.x + cross_squared;
            cross_squared = second_cross.z * second_cross.z + cross_squared;
            auto const inverse_length = engine::fast_inverse_square_root(cross_squared);
            engine::Vector3<float> const normalized = {.x = second_cross.x * inverse_length,
                                                     .y = second_cross.y * inverse_length,
                                                     .z = second_cross.z * inverse_length};
            engine::Vector3<float> side;
            engine::cross_dispatched(axis, normalized, side);
            batch = acquire_quad_batch(batch, budget, shader);
            auto const scaled_x = direction.x * streak_length;
            auto const scaled_y = direction.y * streak_length;
            auto const scaled_z = direction.z * streak_length;
            auto const tail_x = position.x - scaled_x;
            auto const tail_y = position.y - scaled_y;
            auto const tail_z = position.z - scaled_z;
            write_quad(batch, color,
                       {{
                           {.x = position.x - side.x, .y = position.y - side.y, .z = position.z - side.z},
                           {.x = position.x + side.x, .y = position.y + side.y, .z = position.z + side.z},
                           {.x = tail_x + side.x, .y = tail_y + side.y, .z = tail_z + side.z},
                           {.x = tail_x - side.x, .y = tail_y - side.y, .z = tail_z - side.z},
                       }},
                       {{LOWER_LEFT, LOWER_RIGHT, UPPER_RIGHT, UPPER_LEFT}});
        }
    } else {
        engine::Vector3<float> up;
        engine::Vector3<float> right;
        view_state->up_and_right(up, right);
        auto const count = particle_count;
        if (count < 1) {
            return;
        }
        auto const sum_x = right.x + up.x;
        auto const sum_y = right.y + up.y;
        auto const sum_z = right.z + up.z;
        auto const sum_scaled_x = sum_x * particle_size;
        auto const sum_scaled_y = sum_y * particle_size;
        auto const sum_scaled_z = particle_size * sum_z;
        auto const difference_x = right.x - up.x;
        auto const difference_y = right.y - up.y;
        auto const difference_z = right.z - up.z;
        auto const difference_scaled_x = difference_x * particle_size;
        auto const difference_scaled_y = difference_y * particle_size;
        auto const difference_scaled_z = particle_size * difference_z;
        for (auto index = count - 1; index >= 0; --index) {
            auto const& particle = particles[static_cast<std::size_t>(index)];
            if (!particle.visible) {
                continue;
            }
            auto const color = particle.color;
            batch = acquire_quad_batch(batch, budget, shader);
            auto const& position = particle.position;
            write_quad(batch, color,
                       {{
                           {.x = position.x - sum_scaled_x, .y = position.y - sum_scaled_y, .z = position.z - sum_scaled_z},
                           {.x = difference_scaled_x + position.x, .y = difference_scaled_y + position.y, .z = difference_scaled_z + position.z},
                           {.x = sum_scaled_x + position.x, .y = sum_scaled_y + position.y, .z = sum_scaled_z + position.z},
                           {.x = position.x - difference_scaled_x, .y = position.y - difference_scaled_y, .z = position.z - difference_scaled_z},
                       }},
                       {{LOWER_LEFT, LOWER_RIGHT, UPPER_RIGHT, UPPER_LEFT}});
        }
    }
    if (batch == nullptr) {
        return;
    }
    engine::submit_pool_block(batch, budget);
}

void RainParticleSystem::render_first_splash_pass(engine::ViewState* view_state, ParticleLighting* helper) {
    auto remaining = splash_count;
    auto* const shader = streak_shader.get();
    if (remaining == 0 || shader == nullptr) {
        return;
    }
    auto* const budget = &first_splash_budget;
    budget->expected_bytes = budget->used_bytes;
    budget->used_bytes = 0;
    if (remaining < 1) {
        return;
    }
    engine::TransparentBatch* batch = nullptr;
    auto slot = splash_start;
    for (; remaining != 0; --remaining, ++slot) {
        auto const& splash = splashes[static_cast<std::size_t>(wrapped_splash_slot(slot))];
        if (outside_planes(view_state, splash.position, near_distance, first_splash_end_size)) {
            continue;
        }
        auto const fraction = splash.life * inverse_splash_life;
        auto const remaining_fraction = 1.0f - fraction;
        auto const birth_part = fraction * first_splash_birth_size;
        auto const blended = first_splash_end_size * remaining_fraction + birth_part;
        auto const half_size = splash.scale * blended;
        auto const alpha = static_cast<std::int32_t>(fraction * static_cast<float>(particle_alpha));
        if (!(half_size > 0.0f) && alpha == 0) {
            continue;
        }
        auto const color = helper->lit_color(&splash.position, 0.0f, alpha);
        batch = acquire_quad_batch(batch, budget, shader);
        auto const first_x = splash.first_axis.x * half_size;
        auto const first_y = splash.first_axis.y * half_size;
        auto const first_z = half_size * splash.first_axis.z;
        auto const second_x = splash.second_axis.x * half_size;
        auto const second_y = splash.second_axis.y * half_size;
        auto const second_z = half_size * splash.second_axis.z;
        auto const& position = splash.position;
        write_quad(batch, color,
                   {{
                       {.x = position.x - second_x, .y = position.y - second_y, .z = position.z - second_z},
                       {.x = position.x - first_x, .y = position.y - first_y, .z = position.z - first_z},
                       {.x = second_x + position.x, .y = second_y + position.y, .z = second_z + position.z},
                       {.x = first_x + position.x, .y = first_y + position.y, .z = first_z + position.z},
                   }},
                   {{UPPER_LEFT, LOWER_LEFT, LOWER_RIGHT, UPPER_RIGHT}});
    }
    if (batch == nullptr) {
        return;
    }
    engine::submit_pool_block(batch, budget);
}

void RainParticleSystem::render_second_splash_pass(engine::ViewState* view_state, ParticleLighting* helper) {
    auto remaining = splash_count;
    auto* const shader = splash_shader.get();
    if (remaining == 0 || shader == nullptr) {
        return;
    }
    auto* const budget = &second_splash_budget;
    budget->expected_bytes = budget->used_bytes;
    budget->used_bytes = 0;
    engine::Vector3<float> const negative_forward = {.x = -view_state->camera.rows[0][2],
                                                   .y = -view_state->camera.rows[1][2],
                                                   .z = -view_state->camera.rows[2][2]};
    if (remaining < 1) {
        return;
    }
    engine::TransparentBatch* batch = nullptr;
    auto slot = splash_start;
    for (; remaining != 0; --remaining, ++slot) {
        auto const& splash = splashes[static_cast<std::size_t>(wrapped_splash_slot(slot))];
        auto position = splash.position;
        if (outside_planes(view_state, position, near_distance, second_splash_end_size)) {
            continue;
        }
        auto const fraction = splash.life * inverse_splash_life;
        auto const remaining_fraction = 1.0f - fraction;
        auto const birth_part = second_splash_birth_size * fraction;
        auto const size = second_splash_end_size * remaining_fraction + birth_part;
        auto const& normal = splash.normal;
        auto const weighted_y = negative_forward.y * normal.y;
        auto alignment = negative_forward.x * normal.x + weighted_y;
        alignment = negative_forward.z * normal.z + alignment;
        auto const edge_on = 1.0f - std::fabs(alignment);
        auto const limited = edge_on < 1.0f ? edge_on : 1.0f;
        auto const alpha_factor = edge_on > 0.0f ? limited : 0.0f;
        auto const alpha_scaled = fraction * alpha_factor * 255.0f;
        auto const alpha = static_cast<std::uint32_t>(static_cast<std::int32_t>(alpha_scaled)) & alpha_mask;
        if (!(size > 0.0f) && alpha == 0) {
            continue;
        }
        engine::Vector3<float> axis;
        engine::cross_dispatched(negative_forward, normal, axis);
        auto axis_squared = axis.y * axis.y;
        axis_squared = axis.x * axis.x + axis_squared;
        axis_squared = axis.z * axis.z + axis_squared;
        auto const half_size = size * 0.5f;
        auto const lift_x = normal.x * half_size;
        auto const lift_y = normal.y * half_size;
        auto const lift_z = half_size * normal.z;
        position.x = lift_x + position.x;
        position.y = lift_y + position.y;
        position.z = lift_z + position.z;
        auto const color = helper->lit_color(&position, 0.0f, static_cast<std::int32_t>(alpha));
        batch = acquire_quad_batch(batch, budget, shader);
        auto const inverse_length = engine::fast_inverse_square_root(axis_squared);
        auto const unit_x = axis.x * inverse_length;
        auto const unit_y = axis.y * inverse_length;
        auto const unit_z = axis.z * inverse_length;
        auto const sum_x = size * (normal.x + unit_x);
        auto const sum_y = size * (normal.y + unit_y);
        auto const sum_z = size * (normal.z + unit_z);
        auto const difference_x = size * (unit_x - normal.x);
        auto const difference_y = size * (unit_y - normal.y);
        auto const difference_z = size * (unit_z - normal.z);
        write_quad(batch, color,
                   {{
                       {.x = position.x - difference_x, .y = position.y - difference_y, .z = position.z - difference_z},
                       {.x = position.x - sum_x, .y = position.y - sum_y, .z = position.z - sum_z},
                       {.x = difference_x + position.x, .y = difference_y + position.y, .z = difference_z + position.z},
                       {.x = sum_x + position.x, .y = sum_y + position.y, .z = sum_z + position.z},
                   }},
                   {{UPPER_LEFT, LOWER_LEFT, LOWER_RIGHT, UPPER_RIGHT}});
    }
    if (batch == nullptr) {
        return;
    }
    engine::submit_pool_block(batch, budget);
}
}
