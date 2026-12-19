#include "nolimits/sky_render.hpp"

#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/entity.hpp"
#include "engine/entity_message_skybox_object_test_sun.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/ray.hpp"
#include "engine/ref_object.hpp"
#include "engine/scene_query.hpp"
#include "engine/sun_entity.hpp"
#include "engine/time_service.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "nolimits/sky_billboard.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {

constexpr auto billboard_vertex_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::float_color | engine::DynamicVertexFlag::first_texcoord_two;
constexpr float STEEP_DIRECTION = 0.4f;
constexpr std::uint32_t FLARE_TEXTURE_COUNT = 6;
constexpr auto flare_vertex_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::packed_color | engine::DynamicVertexFlag::first_texcoord_two;
constexpr std::array<float, 4> FLARE_TEXCOORDS_FIRST = {0.0f, 0.0f, 0.0f, 1.0f};
constexpr std::array<float, 4> FLARE_TEXCOORDS_SECOND = {1.0f, 0.0f, 0.0f, 1.0f};
constexpr std::array<float, 4> FLARE_TEXCOORDS_THIRD = {1.0f, 1.0f, 0.0f, 1.0f};
constexpr std::array<float, 4> FLARE_TEXCOORDS_FOURTH = {0.0f, 1.0f, 0.0f, 1.0f};

void close_flare_draw(engine::DynamicDraw* draw) {
    draw->end_primitives();
    engine::end_dynamic_draw(draw);
}

BillboardAxes sun_billboard_axes(engine::SunEntity const* sun, engine::ViewState const* view_state) {
    engine::Vector3<float> const up = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    engine::Vector3<float> const left_input = {.x = -1.0f, .y = 0.0f, .z = 0.0f};
    return billboard_axes(sun->direction, up, view_state->camera.rotate_vector(left_input), sun->camera_forward);
}

engine::Vector4<float> scaled_color(engine::Vector3<float> const& color, float scale, float alpha) {
    return {.x = color.x * scale, .y = color.y * scale, .z = color.z * scale, .w = alpha};
}

std::int32_t centered_magnitude(std::int32_t origin, float coordinate, std::int32_t extent) {
    auto const offset = origin - static_cast<std::int32_t>(coordinate);
    auto const half_extent = extent / 2;
    auto const centered = offset + half_extent;
    auto const magnitude = centered < 0 ? -centered : centered;
    return magnitude << 1;
}

}

void prepare_sun_render(engine::SunEntity* sun, engine::ViewState* view_state, bool lens_flares_enabled) {
    sun->flare_ready = false;
    sun->glow_ready = false;
    sun->projected = false;
    sun->visibility = 0;
    auto const size = sun->billboard_size;
    auto const distance = sun->billboard_distance;
    auto const elevation = sun->elevation;
    auto const glow_height = sun->glow_extent.y;
    auto const widened = size < glow_height ? glow_height : size;
    auto const angle = std::atan2(std::fmax(widened, 0.0f), distance);
    if (elevation + angle < 0.0f) {
        return;
    }
    auto const& direction = sun->direction;
    auto const& translation = view_state->camera.rows;
    sun->world_position.x = direction.x + translation[0][3];
    sun->world_position.y = direction.y + translation[1][3];
    sun->world_position.z = direction.z + translation[2][3];
    sun->camera_position = view_state->camera_position;
    engine::Vector3<float> local;
    engine::transform_point_matrix4x3rm(view_state->view, sun->world_position, local);
    if (!(local.z < 0.0f)) {
        return;
    }
    engine::Vector3<float> const forward_input = {.x = 0.0f, .y = 0.0f, .z = -1.0f};
    sun->camera_forward = engine::normalized(view_state->camera.rotate_vector(forward_input));
    sun->flare_ready = true;
    sun->glow_ready = true;
    if (!lens_flares_enabled) {
        return;
    }
    engine::Vector3<float> window;
    if (!view_state->project(sun->world_position, window)) {
        return;
    }
    sun->projected = true;
    auto const mode = engine::SceneQueryMode::skip_non_solid | engine::SceneQueryMode::alpha_test_non_solid;
    engine::Ray const sun_ray = {.origin = sun->camera_position, .direction = sun->direction};
    if (engine::query_scene_ray(view_state->render_layer_mask, &mode, &sun_ray)) {
        sun->visibility = 0;
        return;
    }
    auto* const scene = engine::get_render_scene();
    if (scene != nullptr) {
        engine::EntityMessageSkyboxObjectTestSun query{&sun->camera_position, &sun->direction};
        if (static_cast<engine::Entity*>(scene)->handle_message(&query)) {
            sun->visibility = 0;
            return;
        }
    }
    auto const horizontal_magnitude = centered_magnitude(view_state->viewport.x, window.x, view_state->viewport.width);
    auto const horizontal = 1.0f - static_cast<float>(horizontal_magnitude) / static_cast<float>(view_state->viewport.width);
    auto const vertical_magnitude = centered_magnitude(view_state->viewport.y, window.y, view_state->viewport.height);
    auto const vertical = 1.0 - static_cast<double>(static_cast<float>(vertical_magnitude) / static_cast<float>(view_state->viewport.height));
    auto const product = static_cast<float>(vertical * static_cast<double>(horizontal));
    auto const clamped = product > 0.0f ? std::fmin(product, 1.0f) : 0.0f;
    auto const steepness = std::fabs(sun->direction.y);
    auto const faded = steepness / STEEP_DIRECTION * clamped;
    auto const result = !(steepness <= STEEP_DIRECTION) ? clamped : faded;
    sun->visibility = sun->flare_intensity * result;
}

void render_sun(engine::SunEntity* sun, engine::RendererContext* context, engine::ViewState* view_state) {
    auto const& direction = sun->direction;
    if (sun->glow_ready && sun->glow_shader.get() != nullptr && sun->glow_intensity > 0.0f &&
        sun->glow_extent.x > 0.0f && sun->glow_extent.y > 0.0f) {
        auto flags = billboard_vertex_flags;
        auto* const draw = engine::begin_dynamic_draw(context, sun->glow_shader.get(), &flags);
        auto const alpha = sun->glow_intensity;
        auto const axes = sun_billboard_axes(sun, view_state);
        auto const size = sun->billboard_distance;
        auto const horizontal = engine::normalized(engine::Vector3<float>{.x = direction.x, .y = 0.0f, .z = direction.z});
        auto const offset_x = horizontal.x * size;
        auto const offset_y = horizontal.y * size;
        auto const offset_z = size * horizontal.z;
        engine::Vector3<float> const center = {
            .x = offset_x + sun->camera_position.x,
            .y = offset_y + sun->camera_position.y,
            .z = offset_z + sun->camera_position.z,
        };
        auto const extent_first = sun->glow_extent.x;
        auto const extent_second = sun->glow_extent.y;
        engine::Vector3<float> const first = {.x = axes.first.x * extent_first, .y = axes.first.y * extent_first, .z = extent_first * axes.first.z};
        engine::Vector3<float> const second = {
            .x = axes.second.x * extent_second, .y = axes.second.y * extent_second, .z = extent_second * axes.second.z};
        draw->begin_primitives(engine::DynamicPrimitiveType::triangle_strip);
        draw->draw_billboard(billboard_corners(center, first, second), scaled_color(sun->first_horizon_color, 0.9f, alpha), scaled_color(sun->second_horizon_color, 0.9f, alpha));
        draw->end_primitives();
        engine::end_dynamic_draw(draw);
    }
    if (!sun->flare_ready || sun->flare_shader.get() == nullptr || !(sun->flare_intensity > 0.0f) ||
        !(sun->billboard_size > 0.0f)) {
        return;
    }
    auto flags = billboard_vertex_flags;
    auto* const draw = engine::begin_dynamic_draw(context, sun->flare_shader.get(), &flags);
    auto const scale = sun->flare_intensity;
    auto const alpha = scale > 0.0f ? std::fmin(scale, 1.0f) : 0.0f;
    auto const axes = sun_billboard_axes(sun, view_state);
    auto const distance = sun->billboard_distance;
    auto const scaled_direction = engine::Vector3<float>{.x = distance * direction.x, .y = distance * direction.y, .z = distance * direction.z};
    auto const center = scaled_direction + sun->camera_position;
    auto const size = sun->billboard_size;
    engine::Vector3<float> const first = {.x = size * axes.first.x, .y = size * axes.first.y, .z = size * axes.first.z};
    engine::Vector3<float> const second = {.x = size * axes.second.x, .y = size * axes.second.y, .z = size * axes.second.z};
    draw->begin_primitives(engine::DynamicPrimitiveType::triangle_strip);
    draw->draw_billboard(billboard_corners(center, first, second), scaled_color(sun->first_horizon_color, 1.5f, alpha), scaled_color(sun->second_horizon_color, 1.5f, alpha));
    draw->end_primitives();
    engine::end_dynamic_draw(draw);
}

void render_sun_lens_flares(engine::SunEntity* sun, engine::RendererContext* context, engine::ViewState*) {
    if (!sun->projected) {
        return;
    }
    if (engine::engine_time().mode == engine::TimeServiceMode::editor) {
        sun->displayed_visibility = sun->visibility;
        if (sun->displayed_visibility == 0.0f) {
            return;
        }
    } else if (sun->displayed_visibility == 0.0f) {
        return;
    }
    auto const& camera_position = sun->camera_position;
    auto const& camera_forward = sun->camera_forward;
    auto const forward_offset = camera_forward * sun->flare_range.x;
    auto const anchor = camera_position + forward_offset;
    auto const sun_offset = engine::normalized(sun->world_position - camera_position);
    auto const sun_point = camera_position + sun_offset;
    auto const flare_axis = sun_point - anchor;
    auto const axis_first = engine::normalized(flare_axis);
    engine::Vector3<float> axis_second;
    engine::cross(axis_first, camera_forward, axis_second);
    engine::DynamicDraw* draw = nullptr;
    engine::Shader* previous_shader = nullptr;
    auto const visibility = sun->displayed_visibility;
    for (auto const& flare : sun->flare_elements) {
        auto const texture_index = static_cast<std::uint32_t>(flare.texture_index);
        if (texture_index >= FLARE_TEXTURE_COUNT) {
            continue;
        }
        auto* const shader = sun->flare_shaders[texture_index].get();
        if (shader == nullptr) {
            continue;
        }
        if (shader != previous_shader) {
            if (draw != nullptr) {
                close_flare_draw(draw);
            }
            auto flags = flare_vertex_flags;
            draw = engine::begin_dynamic_draw(context, shader, &flags);
            draw->begin_primitives(engine::DynamicPrimitiveType::quads);
            previous_shader = shader;
        }
        auto const position = flare.parameters.x;
        auto const size = flare.parameters.y;
        auto const extent = size * sun->flare_range.y;
        auto const first_scaled = axis_first * extent;
        auto const second_scaled = axis_second * extent;
        auto const placed = flare_axis * position;
        auto const center = anchor + placed;
        auto& buffer = *draw;
        buffer.float_color = {flare.parameters.z * visibility, flare.parameters.w * visibility, visibility * flare.scale, 1.0f};
        buffer.current_color_type = engine::VertexColorFormat::floating_point;
        buffer.first_texcoord = FLARE_TEXCOORDS_FIRST;
        auto const plus_first = first_scaled + center;
        auto const minus_first = center - first_scaled;
        auto first_corner = second_scaled + plus_first;
        draw->vertex_at(&first_corner.x);
        buffer.first_texcoord = FLARE_TEXCOORDS_SECOND;
        auto second_corner = second_scaled + minus_first;
        draw->vertex_at(&second_corner.x);
        buffer.first_texcoord = FLARE_TEXCOORDS_THIRD;
        auto third_corner = minus_first - second_scaled;
        draw->vertex_at(&third_corner.x);
        buffer.first_texcoord = FLARE_TEXCOORDS_FOURTH;
        auto fourth_corner = plus_first - second_scaled;
        draw->vertex_at(&fourth_corner.x);
    }
    if (draw != nullptr) {
        close_flare_draw(draw);
    }
}
}
