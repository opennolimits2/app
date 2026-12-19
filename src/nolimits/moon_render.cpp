#include "nolimits/sky_render.hpp"

#include "engine/dynamic_draw.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "nolimits/park_environment.hpp"
#include "nolimits/sky_billboard.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr auto moon_vertex_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::float_color | engine::DynamicVertexFlag::first_texcoord_two;
constexpr std::int32_t PHASE_STEP_COUNT = 8;
constexpr double PHASE_STEP = 1.0 / 7.0;

double unit_clamp(double value) {
    return value > 0.0 ? std::fmin(value, 1.0) : 0.0;
}

float texture_coordinate(float value) {
    return static_cast<float>(static_cast<double>(value) * 0.5 + 0.5);
}

struct PhaseFan {
    engine::DynamicDraw* draw;
    engine::DynamicDraw& buffer;
    engine::Vector3<float> center;
    engine::Vector3<float> first;
    engine::Vector3<float> second;

    void texcoord(float x, float y, float z, float w) {
        buffer.first_texcoord = {x, y, z, w};
    }

    void place(engine::Vector3<float> const& position) {
        draw->vertex_at(&position.x);
    }
};

engine::Vector3<float> scaled(engine::Vector3<float> const& vector, float factor) {
    return {.x = vector.x * factor, .y = vector.y * factor, .z = vector.z * factor};
}

float phase_direction(float phase) {
    auto const raw = phase * 2.0f + -1.0f;
    return raw > -1.0f ? std::fmin(raw, 1.0f) : -1.0f;
}

void draw_waning_phase(PhaseFan& fan, float brightness) {
    auto const doubled = brightness + brightness;
    auto const phase = doubled > 0.0f ? std::fmin(doubled, 1.0f) : 0.0f;
    auto const k = phase_direction(phase);
    auto const& c = fan.center;
    auto const& a = fan.first;
    auto const& b = fan.second;
    fan.texcoord(1.0f, 0.0f, 0.0f, 1.0f);
    fan.place((c + a) - b);
    fan.texcoord(1.0f, 1.0f, 0.0f, 1.0f);
    fan.place((c + a) + b);
    fan.texcoord(1.0f - phase, 0.5f, 0.0f, 1.0f);
    fan.place(c - scaled(a, k));
    for (std::int32_t step = 1; step != PHASE_STEP_COUNT; ++step) {
        auto const previous = static_cast<double>(step - 1);
        auto const current = static_cast<double>(step);
        auto const previous_fraction = static_cast<float>(unit_clamp(previous * PHASE_STEP));
        auto const current_fraction = static_cast<float>(unit_clamp(current * PHASE_STEP));
        auto const previous_radius = std::sqrt(1.0f - previous_fraction * previous_fraction);
        auto const previous_scale = k * previous_radius;
        auto const current_radius = std::sqrt(1.0f - current_fraction * current_fraction);
        auto const current_scale = k * current_radius;
        fan.texcoord(1.0f, 0.0f, 0.0f, 1.0f);
        fan.place((c + a) - b);
        fan.texcoord(texture_coordinate(-previous_scale), texture_coordinate(-previous_fraction), 0.0f, 1.0f);
        fan.place((c - scaled(a, previous_scale)) - scaled(b, previous_fraction));
        fan.texcoord(texture_coordinate(-current_scale), texture_coordinate(-current_fraction), 0.0f, 1.0f);
        fan.place((c - scaled(a, current_scale)) - scaled(b, current_fraction));
        auto const previous_complement = static_cast<float>(unit_clamp(1.0 - previous * PHASE_STEP));
        auto const current_complement = static_cast<float>(unit_clamp(1.0 - current * PHASE_STEP));
        auto const previous_complement_radius = std::sqrt(1.0f - previous_complement * previous_complement);
        auto const previous_complement_scale = k * previous_complement_radius;
        auto const current_complement_radius = std::sqrt(1.0f - current_complement * current_complement);
        auto const current_complement_scale = k * current_complement_radius;
        fan.texcoord(1.0f, 1.0f, 0.0f, 1.0f);
        fan.place((c + a) + b);
        fan.texcoord(texture_coordinate(-previous_complement_scale), texture_coordinate(previous_complement), 0.0f, 1.0f);
        fan.place((c - scaled(a, previous_complement_scale)) + scaled(b, previous_complement));
        fan.texcoord(texture_coordinate(-current_complement_scale), texture_coordinate(current_complement), 0.0f, 1.0f);
        fan.place((c - scaled(a, current_complement_scale)) + scaled(b, current_complement));
    }
}

void draw_waxing_phase(PhaseFan& fan, float brightness) {
    auto const raw = static_cast<double>(brightness) + -0.5;
    auto const mirrored = raw * -2.0 + 1.0;
    auto const phase = static_cast<float>(unit_clamp(mirrored));
    auto const k = phase_direction(phase);
    auto const& c = fan.center;
    auto const& a = fan.first;
    auto const& b = fan.second;
    fan.texcoord(0.0f, 1.0f, 0.0f, 1.0f);
    fan.place((c - a) + b);
    fan.texcoord(0.0f, 0.0f, 0.0f, 1.0f);
    fan.place((c - a) - b);
    fan.texcoord(phase, 0.5f, 0.0f, 1.0f);
    fan.place(scaled(a, k) + c);
    for (std::int32_t step = 1; step != PHASE_STEP_COUNT; ++step) {
        auto const previous = static_cast<double>(step - 1);
        auto const current = static_cast<double>(step);
        auto const previous_fraction = static_cast<float>(unit_clamp(previous * PHASE_STEP));
        auto const current_fraction = static_cast<float>(unit_clamp(current * PHASE_STEP));
        auto const previous_radius = std::sqrt(1.0f - previous_fraction * previous_fraction);
        auto const previous_scale = k * previous_radius;
        auto const current_radius = std::sqrt(1.0f - current_fraction * current_fraction);
        auto const current_scale = k * current_radius;
        fan.texcoord(0.0f, 0.0f, 0.0f, 1.0f);
        fan.place((c - a) - b);
        fan.texcoord(texture_coordinate(current_scale), texture_coordinate(-current_fraction), 0.0f, 1.0f);
        fan.place((scaled(a, current_scale) + c) - scaled(b, current_fraction));
        fan.texcoord(texture_coordinate(previous_scale), texture_coordinate(-previous_fraction), 0.0f, 1.0f);
        fan.place((scaled(a, previous_scale) + c) - scaled(b, previous_fraction));
        auto const previous_complement = static_cast<float>(unit_clamp(1.0 - previous * PHASE_STEP));
        auto const current_complement = static_cast<float>(unit_clamp(1.0 - current * PHASE_STEP));
        auto const previous_complement_radius = std::sqrt(1.0f - previous_complement * previous_complement);
        auto const previous_complement_scale = k * previous_complement_radius;
        auto const current_complement_radius = std::sqrt(1.0f - current_complement * current_complement);
        auto const current_complement_scale = k * current_complement_radius;
        fan.texcoord(0.0f, 1.0f, 0.0f, 1.0f);
        fan.place((c - a) + b);
        fan.texcoord(texture_coordinate(current_complement_scale), texture_coordinate(current_complement), 0.0f, 1.0f);
        fan.place((scaled(a, current_complement_scale) + c) + scaled(b, current_complement));
        fan.texcoord(texture_coordinate(previous_complement_scale), texture_coordinate(previous_complement), 0.0f, 1.0f);
        fan.place((scaled(a, previous_complement_scale) + c) + scaled(b, previous_complement));
    }
}

void draw_moon_phase(engine::DynamicDraw* draw, engine::Vector3<float> const& center, engine::Vector3<float> const& first,
                     engine::Vector3<float> const& second, float brightness) {
    PhaseFan fan = {.draw = draw, .buffer = *draw, .center = center, .first = first, .second = second};
    if (brightness < 0.5f) {
        draw_waning_phase(fan, brightness);
        return;
    }
    draw_waxing_phase(fan, brightness);
}
}

void render_moon(engine::MoonEntity* moon, engine::RendererContext* context, engine::ViewState* view_state) {
    auto const& halo_shader = moon->first_shader;
    if (halo_shader == nullptr) {
        return;
    }
    auto const& phase_shader = moon->second_shader;
    if (phase_shader == nullptr) {
        return;
    }
    auto const& direction = moon->direction;
    auto const& translation = view_state->camera.rows;
    auto const distance = moon->billboard_distance;
    auto const scaled_x = distance * direction.x;
    auto const scaled_y = distance * direction.y;
    auto const scaled_z = distance * direction.z;
    engine::Vector3<float> const position = {.x = translation[0][3] + scaled_x, .y = translation[1][3] + scaled_y, .z = translation[2][3] + scaled_z};
    engine::Vector3<float> local;
    engine::transform_point_matrix4x3rm(view_state->view, position, local);
    if (!(local.z < 0.0f)) {
        return;
    }
    engine::Vector3<float> const forward_input = {.x = 0.0f, .y = 0.0f, .z = -1.0f};
    auto const forward = engine::normalized(view_state->camera.rotate_vector(forward_input));
    engine::Vector3<float> const up = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    engine::Vector3<float> const left = {.x = -1.0f, .y = 0.0f, .z = 0.0f};
    engine::Matrix4x3rm<float> rotation;
    rotation.set_rotation_around_z(moon->size);
    auto const rotated_up = rotation.rotate_vector(up);
    auto const rotated_left = rotation.rotate_vector(left);
    auto const axes = billboard_axes(direction, rotated_up, view_state->camera.rotate_vector(rotated_left), forward);
    auto const size = moon->billboard_size;
    engine::Vector3<float> const first = {.x = axes.first.x * size, .y = axes.first.y * size, .z = size * axes.first.z};
    engine::Vector3<float> const second = {.x = axes.second.x * size, .y = axes.second.y * size, .z = size * axes.second.z};
    auto flags = moon_vertex_flags;
    auto* const halo_draw = engine::begin_dynamic_draw(context, halo_shader.get(), &flags);
    auto const halo_alpha = moon->intensity * 0.0001f;
    halo_draw->begin_primitives(engine::DynamicPrimitiveType::triangle_strip);
    auto& halo_buffer = *halo_draw;
    halo_buffer.float_color = {1.0f, 1.0f, 1.0f, halo_alpha};
    halo_buffer.current_color_type = engine::VertexColorFormat::floating_point;
    auto const corners = billboard_corners(position, first, second);
    halo_buffer.first_texcoord = {0.0f, 0.0f, 0.0f, 1.0f};
    halo_draw->vertex_at(&corners[0].x);
    halo_buffer.first_texcoord = {1.0f, 0.0f, 0.0f, 1.0f};
    halo_draw->vertex_at(&corners[1].x);
    halo_buffer.first_texcoord = {0.0f, 1.0f, 0.0f, 1.0f};
    halo_draw->vertex_at(&corners[2].x);
    halo_buffer.first_texcoord = {1.0f, 1.0f, 0.0f, 1.0f};
    halo_draw->vertex_at(&corners[3].x);
    halo_draw->end_primitives();
    engine::end_dynamic_draw(halo_draw);
    auto phase_flags = moon_vertex_flags;
    auto* const phase_draw = engine::begin_dynamic_draw(context, phase_shader.get(), &phase_flags);
    phase_draw->begin_primitives(engine::DynamicPrimitiveType::triangles);
    auto& phase_buffer = *phase_draw;
    phase_buffer.float_color = {1.0f, 1.0f, 1.0f, moon->intensity};
    phase_buffer.current_color_type = engine::VertexColorFormat::floating_point;
    draw_moon_phase(phase_draw, position, first, second, moon->brightness);
    phase_draw->end_primitives();
    engine::end_dynamic_draw(phase_draw);
}
}
