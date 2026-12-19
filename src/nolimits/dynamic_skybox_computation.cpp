#include "nolimits/dynamic_skybox_computation.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/color_space.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shader_program.hpp"
#include "engine/texture.hpp"
#include "engine/texture_creation.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "nolimits/dynamic_skybox_runnable.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_environment.hpp"
#include "nolimits/park_owned_object.hpp"
#include "nolimits/sky_luminance_model.hpp"
#include "nolimits/sky_model.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace nolimits {
namespace {
constexpr std::int32_t SMALL_FACE_SIZE = 0x20;

constexpr std::int32_t LARGE_FACE_SIZE = 0x40;

constexpr std::int32_t SMALL_PIXEL_COUNT = 0x400;

constexpr std::int32_t LARGE_PIXEL_COUNT = 0x1000;

constexpr engine::TextureFlag face_texture_flags =
    engine::TextureFlag::srgb | engine::TextureFlag::streaming | engine::TextureFlag::cube_map | engine::clamped_texture_flags;

constexpr std::int32_t FACE_COUNT = 6;

constexpr std::int32_t FACE_TEXTURE_GLOBAL_SLOT = 8;

constexpr engine::TextureFlag sky_texture_flags = engine::TextureFlag::no_resize | engine::TextureFlag::no_compress;

constexpr auto sky_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                     engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                     engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                                     engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::linear_rgb_to_gamma;

constexpr std::uint32_t sky_program_extended_options = 0x800;

constexpr auto sky_shader_flags = engine::ShaderFlag::screen_space | engine::ShaderFlag::float_color;

constexpr std::int32_t FIRST_ENGINE_TEXTURE = 0x2f;

constexpr std::array<engine::FloatCurveKey,14> LUMINANCE_KEYS = {{
    {.position = -0.3f, .value = 0.0f},
    {.position = -0.25f, .value = 0.001105f},
    {.position = -0.2f, .value = 0.004675f},
    {.position = 0.0f, .value = 0.034f},
    {.position = 0.1f, .value = 0.051000003f},
    {.position = 0.2f, .value = 0.068f},
    {.position = 0.3f, .value = 0.07055f},
    {.position = 0.4f, .value = 0.0765f},
    {.position = 0.5f, .value = 0.1105f},
    {.position = 0.6f, .value = 0.1445f},
    {.position = 0.8f, .value = 0.2125f},
    {.position = 1.0f, .value = 0.272f},
    {.position = 1.2f, .value = 0.45900002f},
    {.position = 1.6f, .value = 0.6545f},
}};

constexpr std::array<engine::FloatCurveKey,6> CLEAR_SUN_PARAMETER_KEYS = {{
    {.position = -0.19198622f, .value = 0.0f},
    {.position = -0.09599311f, .value = 0.2f},
    {.position = 0.0f, .value = 0.5f},
    {.position = 0.17453292f, .value = 0.92f},
    {.position = 0.38397244f, .value = 0.99f},
    {.position = 0.5235988f, .value = 1.0f},
}};

constexpr std::array<engine::FloatCurveKey,7> TINTED_SUN_PARAMETER_KEYS = {{
    {.position = -0.19198622f, .value = 0.0f},
    {.position = 0.0f, .value = 0.09f},
    {.position = 0.17453292f, .value = 0.13f},
    {.position = 0.34906584f, .value = 0.17f},
    {.position = 0.43633232f, .value = 0.19f},
    {.position = 0.5235988f, .value = 0.23f},
    {.position = 0.9773844f, .value = 0.42f},
}};

constexpr std::array<engine::FloatCurveKey,4> FOG_SUN_PARAMETER_KEYS = {{
    {.position = 0.0000144445f, .value = 1.0f},
    {.position = 8.0e-7f, .value = 0.85f},
    {.position = 1.0e-9f, .value = 0.76f},
    {.position = 0.0f, .value = 0.73f},
}};

constexpr std::array<engine::FloatCurveKey,5> FOG_FADE_KEYS = {{
    {.position = 0.0f, .value = 0.0f},
    {.position = 0.00013f, .value = 0.0f},
    {.position = 0.001f, .value = 0.7f},
    {.position = 0.01f, .value = 1.0f},
    {.position = 0.05f, .value = 1.0f},
}};

struct ContextAcquisition {
    engine::RendererContextLock lock;

    ContextAcquisition() : lock(engine::Renderer::instance()) {}
};
}

std::shared_ptr<engine::Shader> DynamicSkyboxComputation::create_sky_shader(engine::JobState& job, engine::Material* material,
                                                                          std::shared_ptr<engine::ShaderProgram> const& program, char const* core) {
    program->shader_core.assign(core);
    material->set_shader_program(program);
    engine::FilePath const directory;
    auto flags = sky_shader_flags;
    return engine::create_material_shader(job, material, directory, nullptr, &flags, 0);
}

std::shared_ptr<engine::ShaderProgram> DynamicSkyboxComputation::make_sky_program() {
    auto program = engine::make_shader_program();
    program->render_path = engine::RenderPath::forward;
    program->options |= sky_program_options;
    program->extended_options |= sky_program_extended_options;
    return program;
}

void DynamicSkyboxComputation::initialize_curves() {
    luminance_curve.keys.reserve(LUMINANCE_KEYS.size());
    luminance_curve.slope_before = 0;
    luminance_curve.slope_after = 0;
    luminance_curve.set_keys(LUMINANCE_KEYS);
    clear_sun_parameter_curve.set_keys(CLEAR_SUN_PARAMETER_KEYS);
    tinted_sun_parameter_curve.set_keys(TINTED_SUN_PARAMETER_KEYS);
    fog_sun_parameter_curve.set_keys(FOG_SUN_PARAMETER_KEYS);
}

DynamicSkyboxComputation::DynamicSkyboxComputation(engine::JobState& job, Park* park, bool upper_half, float first)
    : sky_park(park) {
    ContextAcquisition acquisition;
    auto* const context = acquisition.lock.context;
    auto* const renderer = engine::Renderer::instance();
    auto const small_faces = renderer->get_boolean(engine::RendererBoolean::seamless_cube_maps);
    auto const face_size = small_faces ? SMALL_FACE_SIZE : LARGE_FACE_SIZE;
    if (!std::has_single_bit(static_cast<std::uint32_t>(face_size))) {
        engine::Tools::intern_error("invalid parameter");
    }
    this->face_size = face_size;
    clips_lower_faces = upper_half;
    lower_face_fraction = first > 0 ? std::fmin(first, 1.0f) : 0.0f;
    fade = 0.5f;
    blue_first = renderer->get_boolean(engine::RendererBoolean::bgra_upload_preferred);
    auto const pixel_count = small_faces ? SMALL_PIXEL_COUNT : LARGE_PIXEL_COUNT;
    face_pixels = std::make_unique<std::uint32_t[]>(static_cast<std::size_t>(pixel_count * FACE_COUNT));
    auto* const pixels = face_pixels.get();
    fog_fade.set_keys(FOG_FADE_KEYS);
    initialize_curves();
    auto texture_flags = face_texture_flags;
    face_texture = engine::create_cube_render_texture(face_size, engine::PixelFormat::rgba8, &texture_flags);
    auto const pitch = face_size * 4;
    for (std::int32_t face = 0; face < FACE_COUNT; ++face) {
        face_texture->set_face_pixels(context, pixels + face * pixel_count, pitch, blue_first, 0, face);
    }
    face_texture->advance_texture_name();
    engine::set_global_texture(FACE_TEXTURE_GLOBAL_SLOT, face_texture);
    {
        engine::FilePath const path("base:data/textures/sky/stars.png");
        auto flags = sky_texture_flags;
        auto const type = engine::core_profile_context() ? engine::PixelFormat::r8 : engine::PixelFormat::luminance8;
        loaded_texture = engine::load_texture(job, path, type, &flags, nullptr);
    }
    state = DynamicSkyboxState::idle;
    {
        auto const created = engine::Material::create();
        auto program = make_sky_program();
        program->set_color_from_vertex();
        program->set_constant_alpha(1.0f);
        auto* const unit = program->tex_unit(0);
        unit->set_engine_texture_with_files(FIRST_ENGINE_TEXTURE);
        unit->wrap_mode = engine::WrapMode::clamp;
        unit->set_tc_gen_normal();
        single_texture_shader = create_sky_shader(job, created.get(), program, "result.rgb = tex0; result.a = -1;");
    }
    if (single_texture_shader == nullptr) {
        engine::throw_runtime_exception("cannot create sky rs");
    }
    {
        auto const created = engine::Material::create();
        auto program = make_sky_program();
        program->set_alpha_from_vertex();
        program->set_color_from_vertex();
        auto* const first_unit = program->tex_unit(0);
        first_unit->set_engine_texture_with_files(FIRST_ENGINE_TEXTURE);
        first_unit->wrap_mode = engine::WrapMode::clamp;
        first_unit->set_tc_gen_normal();
        auto* const second_unit = program->tex_unit(1);
        second_unit->set_engine_texture(0x30);
        second_unit->set_tc_gen_base();
        blended_texture_shader = create_sky_shader(job, created.get(), program, "tmp0.r = mul(tex1.r, tex1.r); result.rgb = mad(color.g, tmp0.r, tex0); result.a = -1;");
    }
    if (blended_texture_shader == nullptr) {
        engine::throw_runtime_exception("cannot create sky rs");
    }
}

namespace {
constexpr std::int32_t SECOND_TEXTURE_SLOT = 0x2f;

constexpr std::int32_t FIRST_TEXTURE_SLOT = 0x30;

constexpr std::size_t SKYBOX_TEXTURE_COUNT = 2;

constexpr auto textured_vertex_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::normal | engine::DynamicVertexFlag::float_color |
                                       engine::DynamicVertexFlag::first_texcoord_two;

constexpr auto plain_vertex_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::normal | engine::DynamicVertexFlag::float_color;

constexpr float CUBE_EXTENT = 1000.0f;

constexpr float TEXTURE_TILES = 2.5f;

struct CubeCorners {
    std::array<engine::Vector3<float>, 8> points;
    std::array<engine::Vector3<float>, 8> normals;
};

CubeCorners cube_corners(engine::Vector3<float> const& camera, float lower_fraction) {
    auto const high_x = camera.x + CUBE_EXTENT;
    auto const high_y = camera.y + CUBE_EXTENT;
    auto const low_z = camera.z - CUBE_EXTENT;
    auto const low_x = camera.x - CUBE_EXTENT;
    auto const high_z = camera.z + CUBE_EXTENT;
    auto const lower_offset = lower_fraction * -2.0f + 1.0f;
    auto const scaled_offset = lower_offset * CUBE_EXTENT;
    auto const low_y = scaled_offset + camera.y;
    auto const x_positive = high_x - camera.x;
    auto const y_positive = high_y - camera.y;
    auto const z_negative = -(low_z - camera.z);
    auto const x_negative = low_x - camera.x;
    auto const z_positive = -(high_z - camera.z);
    auto const y_low = low_y - camera.y;
    return {
        .points = {{
            {high_x, high_y, low_z},
            {low_x, high_y, high_z},
            {low_x, high_y, low_z},
            {high_x, high_y, high_z},
            {high_x, low_y, low_z},
            {low_x, low_y, high_z},
            {low_x, low_y, low_z},
            {high_x, low_y, high_z},
        }},
        .normals = {{
            {x_positive, y_positive, z_negative},
            {x_negative, y_positive, z_positive},
            {x_negative, y_positive, z_negative},
            {x_positive, y_positive, z_positive},
            {x_positive, y_low, z_negative},
            {x_negative, y_low, z_positive},
            {x_negative, y_low, z_negative},
            {x_positive, y_low, z_positive},
        }},
    };
}
}

void DynamicSkyboxComputation::render(engine::RendererContext* context, engine::ViewState* view_state) {
    auto const clips = clips_lower_faces;
    auto const lower_fraction = clips ? lower_face_fraction : 1.0f;
    auto const fade = this->fade;
    auto const squared_fade = clips ? fade * fade : fade;
    auto const corners = cube_corners(view_state->camera_position, lower_fraction);
    if (fade == 0.0f) {
        if (face_texture == nullptr) {
            engine::release_global_textures(SECOND_TEXTURE_SLOT, SKYBOX_TEXTURE_COUNT);
            return;
        }
        auto flags = plain_vertex_flags;
        auto* const draw = engine::begin_dynamic_draw(context, single_texture_shader.get(), &flags);
        auto& buffer = *draw;
        buffer.float_color = {0.0f, 0.0f, 0.0f, 0.0f};
        buffer.current_color_type = engine::VertexColorFormat::floating_point;
        engine::set_global_texture(SECOND_TEXTURE_SLOT, face_texture);
        draw->begin_primitives(engine::DynamicPrimitiveType::quads);
        auto vertex = [&](std::size_t corner) {
            buffer.normal = {corners.normals[corner].x, corners.normals[corner].y, corners.normals[corner].z};
            draw->vertex_at(&corners.points[corner].x);
        };
        for (auto const corner : std::array<std::size_t, 12>{0, 4, 7, 3, 1, 5, 6, 2, 0, 3, 1, 2}) {
            vertex(corner);
        }
        if (!clips) {
            for (auto const corner : std::array<std::size_t, 4>{7, 4, 6, 5}) {
                vertex(corner);
            }
        }
        for (auto const corner : std::array<std::size_t, 8>{3, 7, 5, 1, 2, 6, 4, 0}) {
            vertex(corner);
        }
        draw->end_primitives();
        engine::end_dynamic_draw(draw);
        engine::release_global_textures(SECOND_TEXTURE_SLOT, SKYBOX_TEXTURE_COUNT);
        return;
    }
    if (loaded_texture == nullptr || face_texture == nullptr) {
        engine::release_global_textures(SECOND_TEXTURE_SLOT, SKYBOX_TEXTURE_COUNT);
        return;
    }
    auto const bottom_coordinate = (1.0f - lower_fraction) * TEXTURE_TILES;
    auto flags = textured_vertex_flags;
    auto* const draw = engine::begin_dynamic_draw(context, blended_texture_shader.get(), &flags);
    auto const side_fade = fade * 0.1f;
    auto const bottom_fade = squared_fade * 0.1f;
    engine::set_global_texture(SECOND_TEXTURE_SLOT, face_texture);
    engine::set_global_texture(FIRST_TEXTURE_SLOT, loaded_texture);
    draw->begin_primitives(engine::DynamicPrimitiveType::quads);
    auto& buffer = *draw;
    auto vertex = [&](std::size_t corner, float u, float v, float color_fade) {
        buffer.float_color = {0.0f, color_fade, 0.0f, 0.0f};
        buffer.current_color_type = engine::VertexColorFormat::floating_point;
        buffer.first_texcoord = {u, v, 0.0f, 1.0f};
        buffer.normal = {corners.normals[corner].x, corners.normals[corner].y, corners.normals[corner].z};
        draw->vertex_at(&corners.points[corner].x);
    };
    auto upper = [&](std::size_t corner, float u, float v) {
        vertex(corner, u, v, side_fade);
    };
    auto lower = [&](std::size_t corner, float u) {
        vertex(corner, u, bottom_coordinate, bottom_fade);
    };
    upper(0, 0.0f, TEXTURE_TILES);
    lower(4, 0.0f);
    lower(7, TEXTURE_TILES);
    upper(3, TEXTURE_TILES, TEXTURE_TILES);
    upper(1, 0.0f, TEXTURE_TILES);
    lower(5, 0.0f);
    lower(6, TEXTURE_TILES);
    upper(2, TEXTURE_TILES, TEXTURE_TILES);
    upper(0, TEXTURE_TILES, TEXTURE_TILES);
    upper(3, 0.0f, TEXTURE_TILES);
    upper(1, 0.0f, 0.0f);
    upper(2, TEXTURE_TILES, 0.0f);
    if (!clips) {
        upper(7, 0.0f, TEXTURE_TILES);
        upper(4, 0.0f, 0.0f);
        upper(6, TEXTURE_TILES, 0.0f);
        upper(5, TEXTURE_TILES, TEXTURE_TILES);
    }
    upper(3, 0.0f, TEXTURE_TILES);
    lower(7, 0.0f);
    lower(5, TEXTURE_TILES);
    upper(1, TEXTURE_TILES, TEXTURE_TILES);
    upper(2, 0.0f, TEXTURE_TILES);
    lower(6, 0.0f);
    lower(4, TEXTURE_TILES);
    upper(0, TEXTURE_TILES, TEXTURE_TILES);
    draw->end_primitives();
    engine::end_dynamic_draw(draw);
    engine::release_global_textures(SECOND_TEXTURE_SLOT, SKYBOX_TEXTURE_COUNT);
}

void DynamicSkyboxComputation::sky_color(engine::Vector3<float> const& direction, engine::Vector3<float>& color) const {
    if (sky_park == nullptr) {
        return;
    }
    auto const* const sky_model = sky_park->owned_object.get();
    if (sky_model == nullptr) {
        return;
    }
    auto const horizontal = std::sqrt(direction.x * direction.x + direction.z * direction.z);
    auto const zenith_angle = std::min(static_cast<double>(std::atan2(horizontal, direction.y)), 0x1.8a14d57b373dfp0);
    auto const sun_angle = engine::angle_between(direction, sun_direction, true);
    color = sky_model->owned_state->color(zenith_angle, sun_angle);
    engine::rgb_to_hsv(color);
    color.y = engine::unit_clamped(color.y);
    color.z = engine::unit_clamped(color.z);
    auto const scaled_brightness = (std::cos(zenith_angle) * 2.0 + 1.0) * brightness;
    auto const tint_brightness = scaled_brightness <= 0 ? 0.0 : scaled_brightness;
    engine::Vector3<float> tint = {.x = 0.8f, .y = 0.9f, .z = 1.0f};
    engine::rgb_to_hsv(tint);
    tint.z = static_cast<float>(tint_brightness) * 1.9f;
    engine::hsv_to_rgb(tint);
    engine::hsv_to_rgb(color);
    auto const tint_weight = static_cast<float>(tint_amount);
    auto const sky_weight = 1 - tint_weight;
    auto const tinted_blue_sky = sky_weight * color.z;
    auto const tinted_blue_tint = tint.z * tint_weight;
    auto const tinted_red_sky = color.x * sky_weight;
    auto const tinted_red_tint = tint.x * tint_weight;
    auto const tinted_green_sky = color.y * sky_weight;
    auto const tinted_green_tint = tint.y * tint_weight;
    color = {.x = tinted_red_sky + tinted_red_tint, .y = tinted_green_sky + tinted_green_tint, .z = tinted_blue_sky + tinted_blue_tint};
    auto const horizon = horizon_fade.evaluate(static_cast<float>(zenith_angle));
    auto const horizon_weight = horizon > 0 ? 1 - std::fmin(horizon, 1.0f) : 1.0f;
    auto const fog_weight = horizon_weight * fog_fade.evaluate(fog_input);
    auto const clear_weight = 1 - fog_weight;
    auto const fogged_blue_sky = clear_weight * color.z;
    auto const fogged_blue_fog = fog_weight * fog_color.z;
    auto const fogged_red_sky = color.x * clear_weight;
    auto const fogged_red_fog = fog_color.x * fog_weight;
    auto const fogged_green_sky = color.y * clear_weight;
    auto const fogged_green_fog = fog_color.y * fog_weight;
    color = {.x = fogged_red_sky + fogged_red_fog, .y = fogged_green_sky + fogged_green_fog, .z = fogged_blue_sky + fogged_blue_fog};
}

namespace {
constexpr std::int32_t LOWER_FACE = 3;

constexpr std::size_t TRANSMITTANCE_KEY_COUNT = 64;
}

void DynamicSkyboxComputation::prepare() {
    auto const sun_x = sun_direction.x;
    auto const sun_z = sun_direction.z;
    auto const horizontal = std::sqrt(sun_x * sun_x + sun_z * sun_z);
    auto const zenith = static_cast<double>(std::atan2(horizontal, sun_direction.y));
    auto const elevation = static_cast<float>(1.5707963267948966 - zenith);
    auto const luminance_value = luminance_curve.evaluate(elevation);
    auto const luminance = static_cast<double>(luminance_value <= 0 ? 0.0f : luminance_value);
    brightness = luminance * 0.5;
    if (sky_park != nullptr) {
        auto sun_parameter = clear_sun_parameter_curve.evaluate(elevation);
        if (!(tint_amount <= 0)) {
            auto const tinted = tinted_sun_parameter_curve.evaluate(elevation);
            sun_parameter = static_cast<float>(static_cast<double>(sun_parameter) * (1.0 - tint_amount) + tint_amount * static_cast<double>(tinted));
        }
        auto const fog_weight = fog_sun_parameter_curve.evaluate(fog_input);
        if (auto const* const reference = sky_park->owned_object.get(); reference != nullptr) {
            auto const clamped_zenith = std::min(zenith, 0x1.8a14d57b373dfp0);
            auto const weighted_sun_parameter = sun_parameter * fog_weight;
            auto* const model = reference->owned_state.get();
            auto const azimuth = std::atan2(-sun_z, sun_x);
            model->update(2.08, clamped_zenith, luminance, static_cast<double>(azimuth), weighted_sun_parameter);
        }
    }
    fog_color = requested_fog_color;
    horizon_fade.keys.clear();
    auto const altitude = 750.0f;
    auto const extinction = fog_input;
    horizon_fade.keys.reserve(TRANSMITTANCE_KEY_COUNT);
    auto const radius = static_cast<double>(altitude) + 6371000.0;
    auto const squared_sum = radius * radius + 40589641000000.0;
    auto const cross = radius * -12742000.0;
    auto const density = static_cast<double>(extinction);
    auto const ratio = 6371000.0 / radius;
    for (std::size_t index = 0; index < TRANSMITTANCE_KEY_COUNT; ++index) {
        auto const fraction = static_cast<double>(index) / 63.0;
        auto const angle = fraction * 1.5707963267948966;
        auto const rounded_angle = static_cast<double>(static_cast<float>(angle));
        auto const elevation_angle = rounded_angle + 1.5707963267948966;
        auto const incidence = std::asin(ratio * std::sin(elevation_angle));
        auto const remaining = 3.141592653589793 - elevation_angle;
        auto const distance = std::sqrt(cross * std::cos(remaining - incidence) + squared_sum);
        auto const transmittance = engine::unit_clamped(std::exp(distance * density * -(distance * density)));
        auto const value = static_cast<float>(transmittance);
        horizon_fade.set_key(static_cast<float>(1.5707963267948966 - angle), value);
    }
}

std::int32_t DynamicSkyboxComputation::clipped_rows() const {
    auto const rows = static_cast<std::uint32_t>(face_size);
    auto const limit = static_cast<std::uint32_t>(lower_face_fraction * static_cast<float>(rows) + 2.0f);
    return static_cast<std::int32_t>(std::min(rows, limit));
}

void DynamicSkyboxComputation::compute() {
    prepare();
    for (std::int32_t face = 0; face < FACE_COUNT; ++face) {
        if (face == LOWER_FACE && clips_lower_faces) {
            continue;
        }
        auto const rows = face == 2 || face == LOWER_FACE || !clips_lower_faces ? face_size : clipped_rows();
        if (blue_first) {
            compute_face_bgra(face, 0, rows);
        } else {
            compute_face_rgba(face, 0, rows);
        }
    }
}

bool DynamicSkyboxComputation::runnable_finished() const {
    if (!runnable_active) {
        return true;
    }
    ASSERT(runnable != nullptr);
    return std::atomic_ref{runnable->finished}.load(std::memory_order_acquire);
}

void DynamicSkyboxComputation::wait_for_runnable() {
    if (!runnable_active) {
        return;
    }
    ASSERT(runnable != nullptr);
    runnable->wait_until_finished();
    runnable_active = false;
    pending_frames = 0;
}

DynamicSkyboxComputation::~DynamicSkyboxComputation() {
    wait_for_runnable();
    runnable.reset();
    engine::release_global_textures(8, 1);
}

void DynamicSkyboxComputation::update(bool forced, float tint, engine::Vector3<float> const* requested_sun_direction, engine::Vector3<float> const* fog,
                                      float requested_fog_input) {
    auto const requested_tint = static_cast<double>(tint);
    auto unchanged = false;
    if (!forced) {
        auto const sun_change = engine::squared_length(sun_direction - *requested_sun_direction);
        auto const tint_change = std::fabs(static_cast<float>(tint_amount - requested_tint));
        auto const fog_change = engine::squared_length(requested_fog_color - *fog);
        auto const small_change = !(sun_change > 0.0001f) && !(tint_change > 0.01f) &&
                                  !(fog_change > 0.0003844675f);
        if (small_change) {
            if (!change_pending) {
                auto const sun_height = static_cast<double>(requested_sun_direction->y);
                auto const in_twilight = sun_height > -0.3 && sun_height < -0.02;
                auto const sun_threshold = in_twilight ? 2.5e-7f : 1.19716e-5f;
                auto const tiny_change = !(sun_change > sun_threshold) && !(tint_change > 0.001f) &&
                                         !(fog_change > 0.0000153787f);
                unchanged = tiny_change && fog_input == requested_fog_input;
                if (!unchanged) {
                    change_pending = true;
                }
            }
            switch (state) {
            case DynamicSkyboxState::idle:
                if (unchanged) {
                    return;
                }
                change_pending = false;
                sun_direction = *requested_sun_direction;
                tint_amount = requested_tint;
                requested_fog_color = *fog;
                fog_input = requested_fog_input;
                if (runnable == nullptr) {
                    runnable.reset(new DynamicSkyboxRunnable);
                    runnable->computation = this;
                }
                runnable->enqueue(engine::BackgroundJobPriority::relaxed);
                runnable_active = true;
                pending_frames = 0;
                state = DynamicSkyboxState::job_started;
                return;
            case DynamicSkyboxState::job_started:
                ASSERT(runnable_active);
                if (pending_frames++ < 7) {
                    return;
                }
                state = DynamicSkyboxState::waiting_for_job;
                return;
            case DynamicSkyboxState::waiting_for_job:
                ASSERT(runnable_active);
                if (!runnable_finished()) {
                    return;
                }
                wait_for_runnable();
                state = DynamicSkyboxState::publish_face_0;
                return;
            case DynamicSkyboxState::publish_face_0:
                dirty_faces = static_cast<std::uint8_t>(dirty_faces | 0x1u);
                state = DynamicSkyboxState::publish_face_1;
                return;
            case DynamicSkyboxState::publish_face_1:
                dirty_faces = static_cast<std::uint8_t>(dirty_faces | 0x2u);
                state = DynamicSkyboxState::publish_face_2;
                return;
            case DynamicSkyboxState::publish_face_2:
                dirty_faces = static_cast<std::uint8_t>(dirty_faces | 0x4u);
                state = DynamicSkyboxState::publish_face_3;
                return;
            case DynamicSkyboxState::publish_face_3:
                dirty_faces = static_cast<std::uint8_t>(dirty_faces | 0x8u);
                state = DynamicSkyboxState::publish_face_4;
                return;
            case DynamicSkyboxState::publish_face_4:
                dirty_faces = static_cast<std::uint8_t>(dirty_faces | 0x10u);
                state = DynamicSkyboxState::publish_face_5;
                return;
            case DynamicSkyboxState::publish_face_5:
                dirty_faces = static_cast<std::uint8_t>(dirty_faces | 0x20u);
                upload_pending = true;
                state = DynamicSkyboxState::sky_changed;
                return;
            case DynamicSkyboxState::sky_changed:
                sky_changed = true;
                state = DynamicSkyboxState::idle;
                return;
            default:
                return;
            }
        }
    }
    wait_for_runnable();
    sun_direction = *requested_sun_direction;
    tint_amount = requested_tint;
    requested_fog_color = *fog;
    fog_input = requested_fog_input;
    compute();
    dirty_faces = static_cast<std::uint8_t>(dirty_faces | 0x3f);
    upload_pending = true;
    sky_changed = true;
    state = DynamicSkyboxState::idle;
    change_pending = false;
}

void DynamicSkyboxComputation::upload_faces(engine::RendererContext* context) {
    auto const dirty = dirty_faces;
    if (dirty != 0) {
        for (std::int32_t face = 0; face < FACE_COUNT; ++face) {
            if ((dirty & (1u << face)) == 0) {
                continue;
            }
            if (face == LOWER_FACE && clips_lower_faces) {
                continue;
            }
            auto* const texture = face_texture.get();
            if (texture == nullptr) {
                continue;
            }
            auto const size = face_size;
            auto const* const pixels = face_pixels.get() + static_cast<std::uint32_t>(face * size * size);
            texture->set_face_pixels(context, pixels, size * 4, blue_first, 0, face);
        }
        dirty_faces = 0;
    }
    if (upload_pending) {
        upload_pending = false;
        face_texture->advance_texture_name();
    }
    if (!sky_changed) {
        return;
    }
    sky_changed = false;
    if (sky_park == nullptr || sky_park->owned_object == nullptr) {
        return;
    }
    sky_park->owned_object->textures_changed = true;
}
}
