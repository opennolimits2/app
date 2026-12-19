#include "nolimits/weather.hpp"

#include "engine/angle.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/entity.hpp"
#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "engine/graph_tools.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/inverse_square_root.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/noise.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/render_moving_object.hpp"
#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shader_program.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/texture.hpp"
#include "engine/tick_entity_data.hpp"
#include "engine/time_service.hpp"
#include "engine/unit_interval.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_environment.hpp"
#include "nolimits/rain_particle_system.hpp"
#include "nolimits/random_normal.hpp"
#include "nolimits/sky_model.hpp"
#include "nolimits/sky_render.hpp"
#include "nolimits/station.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr auto MAXIMUM_FOG_DENSITY = 0.05f;

constexpr engine::TextureFlag lightning_texture_flags = engine::TextureFlag::srgb_scaling | engine::clamped_texture_flags | engine::TextureFlag::mipmaps;
constexpr std::size_t FILE_NAME_CAPACITY = 6;

void load_lightning_texture(engine::JobState& job, engine::FilePath& path, std::shared_ptr<engine::Texture>& texture, std::string const& file_name) {
    if (texture != nullptr) {
        return;
    }
    engine::FilePath directory("base:data/textures/weather");
    path.assign_moved(directory);
    path.append_component(file_name.c_str());
    auto flags = lightning_texture_flags;
    texture = engine::load_texture(job, path, engine::PixelFormat::rgbx8, &flags, nullptr);
}

float coverage_from_cloud_intensity(float intensity) {
    return static_cast<float>(static_cast<double>(1 - intensity) * 0.52 + static_cast<double>(intensity) * 0.6);
}

void approach(float& current, float target, float time_step, float rate) {
    if (current < target) {
        current = time_step * rate + current;
        if (current > target) {
            current = target;
        }
        return;
    }
    if (current > target) {
        current = time_step * -rate + current;
        if (current < target) {
            current = target;
        }
    }
}

constexpr auto LIGHTNING_DEVIATION = static_cast<double>(0.2f);
constexpr auto FLASH_VARIANT_COUNT = 3;
constexpr auto THUNDER_SOUND_COUNT = 6;
}

double fog_slider_value(double density) {
    auto const scaled = density / 0.05f;
    auto const limited = std::fmin(scaled, 1.0);
    auto const clamped = scaled > 0.0 ? limited : 0.0;
    return std::pow(clamped, 1.0 / 7.0);
}

double fog_density_from_slider_value(double slider) {
    auto const limited = std::fmin(slider, 1.0);
    auto const clamped = slider > 0.0 ? limited : 0.0;
    return std::pow(clamped, 7.0) * 0.05f;
}

float fog_density_from_intensity(float intensity) {
    auto density = std::pow(engine::clamp_to_unit_interval(intensity), 5.0f) * MAXIMUM_FOG_DENSITY;
    if (!(density > 0)) {
        return 0;
    }
    if (density < MAXIMUM_FOG_DENSITY) {
        return density;
    }
    return MAXIMUM_FOG_DENSITY;
}

float fog_intensity_from_density(float density) {
    return std::pow(engine::clamp_to_unit_interval(density / MAXIMUM_FOG_DENSITY), 0.2f);
}

double wind_speed_from_beaufort(double beaufort) {
    return std::pow(beaufort, 1.5) * 0.836;
}

double beaufort_from_wind_speed(double speed) {
    return std::pow(speed / 0.836, 2.0 / 3.0);
}

void WeatherManager::set_fog_intensity(float intensity) {
    fog_intensity = engine::clamp_to_unit_interval(intensity);
}

void WeatherManager::set_wind_intensity(float intensity) {
    wind_intensity = engine::clamp_to_unit_interval(intensity);
}

void WeatherManager::set_rain_intensity(float intensity) {
    rain_intensity = engine::clamp_to_unit_interval(intensity);
}

void WeatherManager::set_snow_intensity(float intensity) {
    snow_intensity = engine::clamp_to_unit_interval(intensity);
}

void WeatherManager::set_overcast_intensity(float intensity) {
    overcast_intensity = engine::clamp_to_unit_interval(intensity);
}

void WeatherManager::set_cloud_intensity(float intensity) {
    cloud_intensity = engine::clamp_to_unit_interval(intensity);
}

void WeatherManager::set_thunder_intensity(float intensity) {
    thunder_intensity = engine::clamp_to_unit_interval(intensity);
}

void WeatherManager::set_fog_density_immediately(float density) {
    auto const intensity = fog_intensity_from_density(density);
    fog_intensity = intensity;
    current_fog_intensity = intensity;
}

void WeatherManager::set_wind_immediately(float azimuth, float speed) {
    wind_azimuth = azimuth;
    auto const intensity =
        static_cast<float>(engine::clamp_to_unit_interval(beaufort_from_wind_speed(static_cast<double>(std::fabs(speed))) / 12.0));
    wind_intensity = intensity;
    current_wind_intensity = intensity;
}

void WeatherManager::set_rain_intensity_immediately(float intensity) {
    auto const clamped = engine::clamp_to_unit_interval(intensity);
    rain_intensity = clamped;
    current_rain_intensity = clamped;
}

void WeatherManager::set_snow_intensity_immediately(float intensity) {
    auto const clamped = engine::clamp_to_unit_interval(intensity);
    snow_intensity = clamped;
    current_snow_intensity = clamped;
}

void WeatherManager::set_overcast_intensity_immediately(float intensity) {
    auto const clamped = engine::clamp_to_unit_interval(intensity);
    overcast_intensity = clamped;
    current_overcast_intensity = clamped;
}

void WeatherManager::set_cloud_intensity_immediately(float intensity) {
    auto const clamped = engine::clamp_to_unit_interval(intensity);
    cloud_intensity = clamped;
    current_cloud_intensity = clamped;
    dynamic_cloud_coverage = coverage_from_cloud_intensity(clamped);
}

void WeatherManager::set_thunder_intensity_immediately(float intensity) {
    auto const clamped = engine::clamp_to_unit_interval(intensity);
    thunder_intensity = clamped;
    current_thunder_intensity = clamped;
}

float WeatherManager::current_wind_speed() const {
    return static_cast<float>(wind_speed_from_beaufort(static_cast<double>(current_wind_intensity * 12.0f)));
}

void WeatherManager::tick(engine::TickEntityData const* data) {
    if (data->paused || !data->last_step) {
        return;
    }
    auto const time_step = data->frame_time;
    approach(current_wind_intensity, wind_intensity, time_step, 0.03f);
    approach(current_rain_intensity, rain_intensity, time_step, 0.04f);
    approach(current_snow_intensity, snow_intensity, time_step, 0.03f);
    approach(current_fog_intensity, fog_intensity, time_step, 0.02f);
    approach(current_overcast_intensity, overcast_intensity, time_step, 0.02f);
    approach(current_cloud_intensity, cloud_intensity, time_step, 0.005f);
    approach(current_thunder_intensity, thunder_intensity, time_step, 0.5f);
    dynamic_cloud_coverage = coverage_from_cloud_intensity(current_cloud_intensity);
    if (current_thunder_intensity < thunder_intensity && lightning_state == LightningState::flash_pending) {
        lightning_state = LightningState::idle;
    }
    update_lightning(time_step);
    update_particle_systems();
}

void WeatherManager::update_lightning(float time_step) {
    switch (lightning_state) {
    case LightningState::idle: {
        if (!(current_thunder_intensity >= 0x1p-22f)) {
            break;
        }
        auto const interval_scale = 3.0f / current_thunder_intensity;
        auto const fraction = static_cast<float>(engine::random_fraction());
        auto const spread = !(fraction >= 0.5f) ? fraction + 0.5f : fraction + fraction;
        auto const interval = interval_scale * spread;
        lightning_countdown = interval > 3.0f ? std::fmin(interval, 60.0f) : 3.0f;
        if (lightning_azimuth < -0.5f) {
            lightning_azimuth = static_cast<float>(engine::random_fraction() * static_cast<double>(6.28318548f));
        } else {
            auto const degrees = static_cast<double>(static_cast<float>(static_cast<double>(lightning_azimuth) * 57.29577951308232));
            auto const deviation = current_thunder_intensity * 120.0f + 2.0f;
            auto const wrapped = static_cast<float>(engine::wrap_degrees(random_normal(0.0, static_cast<double>(deviation)) + degrees, false));
            lightning_azimuth = engine::radians(wrapped);
        }
        auto const loudness = static_cast<double>(current_thunder_intensity);
        auto const volume = static_cast<float>(random_normal(0.0, LIGHTNING_DEVIATION) + loudness);
        thunder_volume = volume > 0.05f ? std::fmin(volume, 1.0f) : 0.05f;
        auto const closeness = static_cast<double>(current_thunder_intensity * -0.8f + 1.0f);
        auto const distance = static_cast<float>(random_normal(0.0, LIGHTNING_DEVIATION) + closeness);
        lightning_distance = distance > 0 ? std::fmin(distance, 1.0f) : 0.0f;
        lightning_flipped = engine::random_fraction() >= 0.5;
        lightning_state = LightningState::flash_pending;
        break;
    }
    case LightningState::flash_pending: {
        lightning_countdown = lightning_countdown - time_step;
        if (!(lightning_countdown <= 0)) {
            break;
        }
        if (!lightning.enabled) {
            auto const scaled = engine::random_fraction() * 3.0;
            auto const rounded = static_cast<std::int32_t>(scaled + (!(scaled >= 0.0) ? -0x1.ffffffffffffcp-2 : 0.5));
            auto const variant = std::max(std::min(rounded, FLASH_VARIANT_COUNT - 1), 0);
            auto const following = variant + 1 == FLASH_VARIANT_COUNT ? 0 : variant + 1;
            flash_variant = static_cast<std::int8_t>(variant == flash_variant ? following : variant);
            lightning.enabled = true;
        }
        flash_time = 0;
        lightning_countdown = lightning_distance * 7.0f;
        lightning_state = LightningState::thunder_pending;
        break;
    }
    case LightningState::thunder_pending: {
        lightning_countdown = lightning_countdown - time_step;
        if (!(lightning_countdown <= 0)) {
            break;
        }
        play_thunder(thunder_volume);
        lightning_state = LightningState::thunder_played;
        break;
    }
    case LightningState::thunder_played: {
        if (lightning.enabled) {
            break;
        }
        lightning_state = LightningState::idle;
        if (current_thunder_intensity == 0) {
            lightning_azimuth = -1;
        }
        break;
    }
    }
    if (!lightning.enabled) {
        return;
    }
    flash_time = flash_time + time_step;
    if (flash_time >= 0.5f) {
        flash_time = 0;
        lightning.enabled = false;
    }
}

void WeatherManager::update_particle_systems() {
    auto const wind_speed = current_wind_speed();
    rain_particles->set_wind(wind_azimuth, wind_speed, current_wind_intensity);
    snow_particles->set_wind(wind_azimuth, wind_speed, current_wind_intensity);
    auto rain = current_rain_intensity;
    auto snow = current_snow_intensity;
    auto const total = rain + snow;
    if (total > 1.0f) {
        auto const scale = 1.0f / total;
        rain = rain * scale;
        snow = snow * scale;
    }
    rain_particles->set_intensity(rain);
    snow_particles->set_intensity(snow);
}

void WeatherManager::play_thunder(float volume) {
    stop_thunder_sounds_except(thunder_sound_index);
    auto candidate = std::max(std::min(static_cast<std::int32_t>(std::floor(engine::random_fraction() * 6.0)), THUNDER_SOUND_COUNT - 1), 0);
    auto const current = thunder_sound_index;
    while (static_cast<std::uint8_t>(current) == static_cast<std::uint8_t>(candidate) ||
           static_cast<std::uint8_t>(previous_thunder_sound_index) == static_cast<std::uint8_t>(candidate)) {
        candidate = static_cast<std::uint8_t>(candidate + 1) == THUNDER_SOUND_COUNT ? 0 : candidate + 1;
    }
    previous_thunder_sound_index = current;
    thunder_sound_index = static_cast<std::int8_t>(candidate);
    auto* sound = thunder_sounds[static_cast<std::size_t>(static_cast<std::int8_t>(candidate))].get();
    if (sound == nullptr) {
        return;
    }
    auto* layer = engine::SoundLayer::instance();
    engine::SoundLayer* lock = nullptr;
    layer->set_gain(lock, sound, engine::clamp_to_unit_interval(volume + 0.3f));
    layer->play(lock, sound, false);
    if (lock != nullptr) {
        lock->unlock();
    }
}

WeatherManager::~WeatherManager() {
    unregister_tick_entity(this);
    for (auto index = lightning_textures.size(); index != 0; --index) {
        lightning_textures[index - 1].reset();
    }
    lightning_shader.reset();
    flash_shader.reset();
}

void WeatherManager::play_end() {
    flash_shader.reset();
    lightning_shader.reset();
    for (auto& sound : thunder_sounds) {
        sound.reset();
    }
    for (auto& texture : lightning_textures) {
        texture.reset();
    }
    lightning_state = LightningState::idle;
    thunder_volume = 0;
    lightning_flipped = false;
    lightning.enabled = false;
}

void WeatherManager::play_begin() {
    engine::JobState job;
    engine::FilePath path;
    lightning_state = LightningState::idle;
    lightning_azimuth = -1.0f;
    lightning.enabled = false;
    lightning_distance = 0;
    flash_time = 0;
    lightning_countdown = 0;
    thunder_volume = 0;
    lightning_flipped = false;
    std::vector<std::string> names;
    names.reserve(FILE_NAME_CAPACITY);
    names.emplace_back("lightning1.png");
    names.emplace_back("lightning2.jpg");
    names.emplace_back("lightning3.jpg");
    load_lightning_texture(job, path, lightning_textures[0], names[0]);
    load_lightning_texture(job, path, lightning_textures[1], names[1]);
    load_lightning_texture(job, path, lightning_textures[2], names[2]);
    names.clear();
    names.emplace_back("thunderbolt3.wav");
    names.emplace_back("thunderbolt4.wav");
    names.emplace_back("thunderbolt5.wav");
    names.emplace_back("121946__hantorio__thunder-close-boem_edit.ogg");
    names.emplace_back("253953__yoyodaman234__thunder-1_edit.ogg");
    names.emplace_back("194364__dave-welsh__thunder-clap-owb-ky-441x16_edit.ogg");
    for (std::size_t index = 0; index != thunder_sounds.size(); ++index) {
        if (thunder_sounds[index] != nullptr) {
            continue;
        }
        auto* const layer = engine::SoundLayer::instance();
        engine::FilePath directory("base:data/sounds/environment");
        path.assign_moved(directory);
        path.append_component(names[index].c_str());
        {
            auto loaded = layer->get_static_sound_from_file(job, path, engine::SoundLoadOption{});
            std::swap(thunder_sounds[index], loaded);
        }
        if (thunder_sounds[index] == nullptr) {
            continue;
        }
        engine::SoundLayer* lock = nullptr;
        layer->set_relative(lock, thunder_sounds[index].get(), true);
        layer->set_gain(lock, thunder_sounds[index].get(), 1.0f);
        if (lock != nullptr) {
            lock->unlock();
        }
    }
}

void WeatherManager::stop_thunder_sounds_except(std::int32_t kept_index) {
    auto* layer = engine::SoundLayer::instance();
    engine::SoundLayer* lock = nullptr;
    for (std::int32_t index = 0; index != THUNDER_SOUND_COUNT; ++index) {
        auto* sound = thunder_sounds[static_cast<std::size_t>(index)].get();
        if (sound != nullptr && kept_index != index) {
            layer->stop(lock, sound);
        }
    }
    if (lock != nullptr) {
        lock->unlock();
    }
}

namespace {
constexpr std::int8_t WEATHER_NO_SOUND_INDEX = -1;

constexpr std::int8_t weather_no_flash_variant = -1;
}

WeatherManager::WeatherManager() {
    flash_shader = {};
    lightning_shader = {};
    lightning_textures = {};
    rain_particles.reset(new RainParticleSystem(false));
    snow_particles.reset(new RainParticleSystem(true));
    fog_intensity = 0;
    current_fog_intensity = 0;
    wind_intensity = 0;
    wind_azimuth = 0;
    current_wind_intensity = 0;
    rain_intensity = 0;
    current_rain_intensity = 0;
    snow_intensity = 0;
    current_snow_intensity = 0;
    overcast_intensity = 0;
    current_overcast_intensity = 0;
    cloud_intensity = 0;
    current_cloud_intensity = 0;
    dynamic_cloud_coverage = 0.52f;
    thunder_intensity = 0;
    current_thunder_intensity = 0;
    lightning_state = LightningState::idle;
    lightning_azimuth = -1.0f;
    lightning.enabled = false;
    lightning_countdown = 0;
    thunder_volume = 0;
    lightning_distance = 0;
    flash_time = 0;
    lightning_flipped = false;
    flash_variant = weather_no_flash_variant;
    lightning.source.direction.y = 1.0f;
    thunder_sound_index = WEATHER_NO_SOUND_INDEX;
    previous_thunder_sound_index = WEATHER_NO_SOUND_INDEX;
    engine::register_tick_entity(this, false);
}

void WeatherManager::render_precipitation(ParticleLighting* helper, engine::ViewState* view_state, engine::Vector3<float> const* camera_velocity) {
    if (rain_particles->particle_count <= 0 && snow_particles->particle_count < 1) {
        return;
    }
    rain_particles->render(view_state, camera_velocity, helper);
    snow_particles->render(view_state, camera_velocity, helper);
}

namespace {
constexpr auto flash_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                       engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                       engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                                       engine::ShaderProgramOption::linear_shading;

constexpr auto lightning_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                           engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                           engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                                           engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::linear_rgb_to_gamma;

constexpr auto shader_creation_flags = engine::ShaderFlag::screen_space;

constexpr auto flash_vertex_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::packed_color;

constexpr auto lightning_vertex_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::packed_color | engine::DynamicVertexFlag::first_texcoord_two;

constexpr std::int32_t LIGHTNING_TEXTURE_SLOT = 0x2f;

constexpr float CELL_SIZE = 1.6f;

constexpr float CUBE_HALF_EXTENT = -4.0f;

constexpr float LIGHTNING_WAVE_PERIOD = 0.35f;

constexpr float LIGHTNING_HEIGHT = 135.0f;

constexpr float LIGHTNING_HALF_HEIGHT = 120.0f;

constexpr std::array<float, 3> LIGHTNING_BRIGHTNESS = {0.9f, 1.1f,
                                                       0.65f};

float flash_ramp(float flash_time) {
    auto const rising = flash_time * 4.0f;
    auto const shifted = flash_time + -0.25f;
    auto const falling_scaled = shifted * 4.0f;
    auto const falling = 1.0f - falling_scaled;
    auto const ramp = !(flash_time <= 0.25f) ? falling : rising;
    auto const limited = std::fmin(ramp, 1.0f);
    return ramp > 0.0f ? limited : 0.0f;
}

void draw_flash_vertex(engine::DynamicDraw* draw, engine::Vector3<float> const& direction, engine::Vector3<float> const& camera, float intensity,
                       float offset_x, float offset_y, float offset_z) {
    auto const y_squared = offset_y * offset_y;
    auto const xy_squared = offset_x * offset_x + y_squared;
    auto const squared = offset_z * offset_z + xy_squared;
    auto const inverse = engine::fast_inverse_square_root(squared);
    auto const scaled_y = offset_y * inverse;
    auto const weighted_y = direction.y * scaled_y;
    auto const scaled_x = offset_x * inverse;
    auto const weighted_xy = scaled_x * direction.x + weighted_y;
    auto const scaled_z = offset_z * inverse;
    auto const alignment = scaled_z * direction.z + weighted_xy;
    auto const limited = std::fmin(alignment, 1.0f);
    auto const clamped = alignment > 0.0f ? limited : 0.0f;
    auto const biased = clamped * intensity + 0.3f;
    auto const alpha = biased * 0.35f;
    auto& buffer = *draw;
    buffer.float_color = {0.8f, 0.9f, 1.0f, alpha};
    buffer.current_color_type = engine::VertexColorFormat::floating_point;
    engine::Vector3<float> const position = {.x = offset_x + camera.x, .y = offset_y + camera.y, .z = offset_z + camera.z};
    draw->vertex_at(&position.x);
}
}

void WeatherManager::draw_flash_face(float intensity, engine::DynamicDraw* draw, engine::Vector3<float> const* direction, engine::Vector3<float> const* camera,
                                       float column_x, float row_x, float plane_x, float column_y, float row_y, float plane_y, float column_z, float row_z,
                                       float plane_z) const {
    auto const plane_offset_x = plane_x * 4.0f;
    auto const plane_offset_y = plane_y * 4.0f;
    auto const plane_offset_z = plane_z * 4.0f;
    for (std::int32_t row = 0; row != 5; ++row) {
        auto const row_start = static_cast<float>(row) * CELL_SIZE + CUBE_HALF_EXTENT;
        auto const row_end = static_cast<float>(row + 1) * CELL_SIZE + CUBE_HALF_EXTENT;
        auto const start_x = row_start * row_x;
        auto const start_y = row_start * row_y;
        auto const start_z = row_start * row_z;
        auto const end_x = row_end * row_x;
        auto const end_y = row_end * row_y;
        auto const end_z = row_end * row_z;
        for (std::int32_t column = 1; column != 6; ++column) {
            auto const column_start = static_cast<float>(column - 1) * CELL_SIZE + CUBE_HALF_EXTENT;
            auto const column_end = static_cast<float>(column) * CELL_SIZE + CUBE_HALF_EXTENT;
            auto const end_column_x = column_end * column_x;
            auto const end_column_y = column_end * column_y;
            auto const end_column_z = column_end * column_z;
            auto const start_column_x = column_start * column_x;
            auto const start_column_y = column_start * column_y;
            auto const start_column_z = column_start * column_z;
            draw_flash_vertex(draw, *direction, *camera, intensity, plane_offset_x + (end_x + end_column_x), plane_offset_y + (end_y + end_column_y),
                              plane_offset_z + (end_z + end_column_z));
            draw_flash_vertex(draw, *direction, *camera, intensity, plane_offset_x + (end_x + start_column_x),
                              plane_offset_y + (end_y + start_column_y), plane_offset_z + (end_z + start_column_z));
            draw_flash_vertex(draw, *direction, *camera, intensity, plane_offset_x + (start_x + start_column_x),
                              plane_offset_y + (start_y + start_column_y), plane_offset_z + (start_z + start_column_z));
            draw_flash_vertex(draw, *direction, *camera, intensity, plane_offset_x + (start_x + end_column_x),
                              plane_offset_y + (start_y + end_column_y), plane_offset_z + (start_z + end_column_z));
        }
    }
}

void WeatherManager::create_flash_shader() {
    engine::JobState job;
    auto const material = engine::Material::create();
    auto const program = engine::make_shader_program();
    program->render_path = engine::RenderPath::forward;
    program->options |= flash_program_options;
    program->set_color_from_vertex();
    program->set_alpha_from_vertex();
    program->set_fade();
    program->shader_core.assign("result = color;");
    material->set_shader_program(program);
    engine::FilePath const directory;
    auto flags = shader_creation_flags;
    flash_shader = engine::create_material_shader(job, material.get(), directory, nullptr, &flags, 0);
}

void WeatherManager::create_lightning_shader() {
    engine::JobState job;
    auto const material = engine::Material::create();
    auto const program = engine::make_shader_program();
    program->render_path = engine::RenderPath::forward;
    program->options |= lightning_program_options;
    program->set_depth_function_always();
    program->set_constant_color(1.0f, 1.0f, 1.0f);
    program->set_alpha_from_vertex();
    program->set_add();
    auto* const unit = program->tex_unit(0);
    unit->set_engine_texture(LIGHTNING_TEXTURE_SLOT);
    unit->set_tc_gen_base();
    program->shader_core.assign("result.rgb = tex0; result.a = mul(color.a, tex0.a);");
    material->set_shader_program(program);
    engine::FilePath const directory;
    auto flags = shader_creation_flags;
    lightning_shader = engine::create_material_shader(job, material.get(), directory, nullptr, &flags, 0);
}

void WeatherManager::render_weather_effects(engine::RendererContext* context, engine::ViewState* view_state) {
    if (!lightning.enabled) {
        return;
    }
    auto const intensity = flash_ramp(flash_time);
    auto const noise = engine::perlin_noise(0.0f, engine::engine_time().frame_end_wrapped_time * 8.2f);
    auto const level = noise * 0.5f + 0.5f;
    auto const flash = level * intensity;
    lightning.ambient = {.x = 0.02f * flash, .y = flash * 0.022f, .z = flash * 0.024f};
    lightning.diffuse = {.x = 0.4f * flash, .y = 0.5f * flash, .z = 0.7f * flash};
    engine::GraphTools::direction_from_angles(lightning.source.direction, 0.47123894f, lightning_azimuth);
    lightning.source.strength = 0.0f;
    if (flash != 0.0f) {
        if (flash_shader == nullptr) {
            create_flash_shader();
        }
        if (flash_shader != nullptr) {
            auto const camera = view_state->camera_position;
            auto const sine = std::sin(lightning_azimuth);
            auto const cosine = std::cos(lightning_azimuth);
            auto const squared = cosine * cosine + (sine * sine + 0.64000005f);
            auto const inverse = engine::fast_inverse_square_root(squared);
            engine::Vector3<float> const direction = {.x = sine * inverse, .y = 0.8f * inverse, .z = inverse * -cosine};
            auto flags = flash_vertex_flags;
            auto* const draw = engine::begin_dynamic_draw(context, flash_shader.get(), &flags);
            draw->begin_primitives(engine::DynamicPrimitiveType::quads);
            draw_flash_face(flash, draw, &direction, &camera, -1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f);
            draw_flash_face(flash, draw, &direction, &camera, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, -1.0f);
            draw_flash_face(flash, draw, &direction, &camera, 0.0f, 0.0f, -1.0f, 0.0f, 1.0f, 0.0f, -1.0f, 0.0f, 0.0f);
            draw_flash_face(flash, draw, &direction, &camera, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f);
            draw_flash_face(flash, draw, &direction, &camera, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f);
            draw_flash_face(flash, draw, &direction, &camera, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f, 0.0f, -1.0f, 0.0f);
            draw->end_primitives();
            engine::end_dynamic_draw(draw);
        }
    }
    if (lightning_distance >= 0.5f) {
        render_lightning(context, view_state);
    }
}

void WeatherManager::render_lightning(engine::RendererContext* context, engine::ViewState* view_state) {
    if (!lightning.enabled) {
        return;
    }
    auto const variant = flash_variant;
    if (variant < 0) {
        return;
    }
    auto const intensity = flash_ramp(flash_time);
    if (intensity == 0.0f) {
        return;
    }
    auto& texture = lightning_textures[static_cast<std::uint8_t>(variant)];
    if (texture == nullptr) {
        return;
    }
    if (lightning_shader == nullptr) {
        create_lightning_shader();
        if (lightning_shader == nullptr) {
            return;
        }
    }
    auto const wave = std::fmod(flash_time, LIGHTNING_WAVE_PERIOD);
    auto const phase = wave / LIGHTNING_WAVE_PERIOD;
    auto const limited = std::fmin(phase, 1.0f);
    auto const scaled_phase = limited * 4.0f;
    auto const step_value = phase > 0.0f ? scaled_phase : 0.0f;
    auto const step = std::max(std::min(static_cast<std::int32_t>(step_value), 3), 0);
    auto const brightness = step <= 2 ? LIGHTNING_BRIGHTNESS[static_cast<std::size_t>(step)] : 1.0f;
    engine::Vector3<float> const up = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    auto const aspect = static_cast<float>(texture->size.width) / static_cast<float>(texture->size.height);
    auto const width_scale = brightness * (aspect * LIGHTNING_HALF_HEIGHT);
    auto const distance = lightning_distance;
    auto const far_term = distance * 1200.0f;
    auto const range = (1.0f - distance) * 300.0f + far_term;
    auto const sine = std::sin(lightning_azimuth);
    auto const cosine = std::cos(lightning_azimuth);
    auto const length = std::sqrt(cosine * cosine + (sine * sine + 0.0f));
    engine::Vector3<float> direction = {};
    if (!(length < 0x1p-22f)) {
        auto const inverse = 1.0f / length;
        direction = {.x = sine * inverse, .y = 0.0f * inverse, .z = inverse * -cosine};
    }
    auto const offset_x = range * direction.x;
    auto const base_x = view_state->camera_position.x + offset_x;
    engine::Vector3<float> right;
    engine::cross_dispatched(direction, up, right);
    auto flags = lightning_vertex_flags;
    auto* const draw = engine::begin_dynamic_draw(context, lightning_shader.get(), &flags);
    auto const offset_z = range * direction.z;
    auto const base_z = view_state->camera_position.z + offset_z;
    auto const right_x_forward = right.x * width_scale;
    auto const right_y_forward = right.y * width_scale;
    auto const right_x_backward = right.x * -width_scale;
    auto const right_y_backward = right.y * -width_scale;
    auto const up_x_lift = up.x * LIGHTNING_HALF_HEIGHT;
    auto const up_y_lift = up.y * LIGHTNING_HALF_HEIGHT;
    auto const up_z_lift = up.z * LIGHTNING_HALF_HEIGHT;
    auto const right_z_forward = width_scale * right.z;
    auto const right_z_backward = right.z * -width_scale;
    engine::Vector3<float> const first = {
        .x = (right_x_forward + up_x_lift) + base_x,
        .y = (right_y_forward + up_y_lift) + LIGHTNING_HEIGHT,
        .z = (right_z_forward + up_z_lift) + base_z,
    };
    engine::Vector3<float> const second = {
        .x = (right_x_backward + up_x_lift) + base_x,
        .y = (right_y_backward + up_y_lift) + LIGHTNING_HEIGHT,
        .z = (right_z_backward + up_z_lift) + base_z,
    };
    engine::Vector3<float> const third = {
        .x = (right_x_backward - up_x_lift) + base_x,
        .y = (right_y_backward - up_y_lift) + LIGHTNING_HEIGHT,
        .z = (right_z_backward - up_z_lift) + base_z,
    };
    engine::Vector3<float> const fourth = {
        .x = (right_x_forward - up_x_lift) + base_x,
        .y = (right_y_forward - up_y_lift) + LIGHTNING_HEIGHT,
        .z = (right_z_forward - up_z_lift) + base_z,
    };
    engine::set_global_texture(LIGHTNING_TEXTURE_SLOT, texture);
    auto const flipped = lightning_flipped & 1;
    draw->begin_primitives(engine::DynamicPrimitiveType::triangle_strip);
    auto& buffer = *draw;
    buffer.float_color = {1.0f, 1.0f, 1.0f, intensity};
    buffer.current_color_type = engine::VertexColorFormat::floating_point;
    auto const near_u = flipped != 0 ? 1.0f : 0.0f;
    auto const far_u = static_cast<float>(flipped ^ 1);
    buffer.first_texcoord = {near_u, 1.0f, 0.0f, 1.0f};
    draw->vertex_at(&first.x);
    buffer.first_texcoord = {far_u, 1.0f, 0.0f, 1.0f};
    draw->vertex_at(&second.x);
    buffer.first_texcoord = {near_u, 0.0f, 0.0f, 1.0f};
    draw->vertex_at(&fourth.x);
    buffer.first_texcoord = {far_u, 0.0f, 0.0f, 1.0f};
    draw->vertex_at(&third.x);
    draw->end_primitives();
    engine::end_dynamic_draw(draw);
    engine::release_global_textures(LIGHTNING_TEXTURE_SLOT, 1);
}
}
