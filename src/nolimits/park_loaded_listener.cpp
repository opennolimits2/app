#include "nolimits/park_loaded_listener.hpp"

#include "engine/ambient_occlusion_helper.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/engine_shutdown.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/frustum.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/light.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material_shader.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/render_state_shader.hpp"
#include "engine/render_submission.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_light_state.hpp"
#include "engine/shader.hpp"
#include "engine/shader_defines.hpp"
#include "engine/texture.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_render_view.hpp"
#include "nolimits/renderer_objects.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/weather.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace nolimits {
namespace {
using engine::ViewState;
}

bool ParkLoadedListener::bucket_spot_lights(engine::ViewState const* view_state) {
    for (auto& bucket : light_buckets) {
        bucket.clear();
    }
    sun_light = nullptr;
    auto const& lights = engine::light_entity_lists()[0];
    auto bucketed = false;
    for (auto const& entry : lights) {
        auto* const light = entry.get();
        if (!light->directional) {
            continue;
        }
        if (light->type == engine::LightType::directional) {
            sun_light = light;
            continue;
        }
        if (light->type != engine::LightType::spot) {
            continue;
        }
        if (!light->volume_enabled) {
            continue;
        }
        auto const smaller_radius = light->volume_range < light->radius ? light->volume_range : light->radius;
        if (smaller_radius < 0x1p-22f) {
            continue;
        }
        if (!engine::frusta_intersect(&light->shadow_frustum, &view_state->frustum)) {
            continue;
        }
        auto const camera_inside = engine::point_inside_frustum(&view_state->camera_position, &light->shadow_frustum, view_state->near * -2.1f);
        auto variant = with_flag(SpotVolumeVariant{}, SpotVolumeVariant::camera_inside, camera_inside);
        if (light->casts_shadows && light->shadow_slot != -1) {
            auto const slot = static_cast<std::uint32_t>(light->shadow_slot);
            variant = with_flag(variant, SpotVolumeVariant::shadow, slot < engine::GLOBAL_TEXTURE_COUNT && engine::RendererLightState::instance().global_textures[slot] != nullptr);
        }
        variant = with_flag(variant, SpotVolumeVariant::cookie, light->cookie_texture != nullptr);
        light_buckets[static_cast<std::size_t>(variant)].push_back(light);
        bucketed = true;
    }
    return bucketed;
}

namespace {
constexpr std::int32_t SHADOW_MAP_TEXTURE_SLOT = 0x2f;

constexpr std::int32_t COOKIE_TEXTURE_SLOT = 0x30;

constexpr std::size_t SPOT_TEXTURE_SLOT_COUNT = 2;

constexpr std::int32_t MAXIMUM_CONE_EXPONENT = 127;

constexpr std::size_t ENVIRONMENT_FRUSTUM_PLANES_INDEX = 0;

constexpr std::size_t ENVIRONMENT_DIRECTION_INDEX = 6;

constexpr std::size_t ENVIRONMENT_SIZE_INDEX = 7;

constexpr std::size_t ENVIRONMENT_CENTER_INDEX = 8;

constexpr std::size_t ENVIRONMENT_COLOR_INDEX = 9;

constexpr std::size_t ENVIRONMENT_SHADOW_MATRIX_INDEX = 10;

constexpr std::size_t ENVIRONMENT_FRUSTUM_POINTS_INDEX = 14;

engine::Vector4<float> homogeneous_direction(engine::LightEntity const* light) {
    return {.x = light->direction.x, .y = light->direction.y, .z = light->direction.z, .w = light->direction_w};
}

std::shared_ptr<engine::Texture const> shadow_texture_reference(std::uint32_t slot) {
    if (slot < engine::GLOBAL_TEXTURE_COUNT) {
        return engine::RendererLightState::instance().global_textures[slot];
    }
    return nullptr;
}
}

void ParkLoadedListener::render_spot_light_volumes(float fog_density, engine::RendererContext* context, engine::ViewState* view_state,
                                                   std::vector<engine::LightEntity*>* bucket, PointLightVolume const* volume, SpotVolumeVariant variant) const {
    auto const view_matrix = view_state->view;
    engine::Matrix4x4<float> camera_matrix;
    engine::convert_to_matrix4x4(view_state->camera, camera_matrix);
    if (bucket->empty()) {
        return;
    }
    auto& environment = engine::mutable_program_environment_parameters();
    auto rendered = false;
    for (auto* const* position = bucket->data(); position != bucket->data() + bucket->size(); ++position) {
        auto* const light = *position;
        if ((light->cookie_texture != nullptr) != has_flag(variant, SpotVolumeVariant::cookie)) {
            continue;
        }
        std::shared_ptr<engine::Texture const> shadow_texture;
        auto const shadow_slot = static_cast<std::int64_t>(light->shadow_slot);
        if ((shadow_slot != -1) != has_flag(variant, SpotVolumeVariant::shadow)) {
            continue;
        }
        auto* const frustum = &light->shadow_frustum;
        auto const margin = view_state->near * -2.1f;
        auto const camera_inside = engine::point_inside_frustum(&view_state->camera_position, frustum, margin);
        if (camera_inside != has_flag(variant, SpotVolumeVariant::camera_inside)) {
            continue;
        }
        if (static_cast<std::int32_t>(shadow_slot) != -1) {
            shadow_texture = shadow_texture_reference(light->shadow_slot);
            if (shadow_texture == nullptr) {
                continue;
            }
        }
        auto const smaller_radius = light->volume_range < light->radius ? light->volume_range : light->radius;
        if (!rendered) {
            context->insert_marker("Spot Volumes...");
        }
        engine::set_global_texture(SHADOW_MAP_TEXTURE_SLOT, shadow_texture);
        engine::set_global_texture(COOKIE_TEXTURE_SLOT, light->cookie_texture);
        engine::Frustum transformed;
        frustum->transform_into(view_matrix, transformed);
        for (std::size_t index = 0; index != transformed.planes.size(); ++index) {
            auto const& plane = transformed.planes[index];
            environment[ENVIRONMENT_FRUSTUM_PLANES_INDEX + index] = {.x = plane.normal.x, .y = plane.normal.y, .z = plane.normal.z, .w = plane.offset};
        }
        auto const direction = view_matrix.transform_homogeneous(homogeneous_direction(light));
        environment[ENVIRONMENT_DIRECTION_INDEX] = {.x = direction.x, .y = direction.y, .z = direction.z, .w = direction.w};
        engine::Vector3<float> center;
        engine::transform_point_matrix4x3rm_dispatched(view_matrix, light->shadow_center, center);
        auto const rotated = view_matrix.rotate_vector(light->size);
        auto length_squared = rotated.y * rotated.y;
        length_squared = rotated.x * rotated.x + length_squared;
        length_squared = rotated.z * rotated.z + length_squared;
        auto const length = std::sqrt(length_squared);
        auto const reciprocal_length = 1.0f / length;
        auto normalized_x = rotated.x * reciprocal_length;
        auto normalized_y = rotated.y * reciprocal_length;
        auto normalized_z = rotated.z * reciprocal_length;
        auto const too_short = length < 0x1p-22f;
        normalized_y = too_short ? 0.0f : normalized_y;
        normalized_x = too_short ? 0.0f : normalized_x;
        normalized_z = too_short ? 0.0f : normalized_z;
        auto const cone_cosine = light->cone_cosine;
        environment[ENVIRONMENT_SIZE_INDEX] = {.x = normalized_x, .y = normalized_y, .z = normalized_z, .w = cone_cosine};
        environment[ENVIRONMENT_CENTER_INDEX] = {.x = center.x, .y = center.y, .z = center.z, .w = 1.0f / (smaller_radius * smaller_radius)};
        auto const scaled_intensity = light->volume_intensity * 0.6f;
        auto intensity = scaled_intensity;
        if (fog_density != 0.0f) {
            auto const fogged_distance = direction.z * fog_density;
            auto const negated_distance = -(direction.z * fog_density);
            intensity = std::exp(fogged_distance * negated_distance) * scaled_intensity;
        }
        float cone_exponent = 127.0f;
        if (cone_cosine >= 0x1p-22f) {
            auto const ratio = -2.7333682f / std::log(cone_cosine);
            auto const bias = ratio >= 0.0f ? 0.5 : -0x1.ffffffffffffcp-2;
            auto const rounded = static_cast<std::int32_t>(bias + static_cast<double>(ratio));
            auto clamped = rounded < MAXIMUM_CONE_EXPONENT ? rounded : MAXIMUM_CONE_EXPONENT;
            clamped = clamped > 0 ? clamped : 0;
            cone_exponent = static_cast<float>(clamped);
        }
        environment[ENVIRONMENT_COLOR_INDEX] = {
            .x = light->color.x * intensity,
            .y = light->color.y * intensity,
            .z = light->color.z * intensity,
            .w = cone_exponent,
        };
        if (shadow_texture != nullptr || light->cookie_texture != nullptr) {
            engine::Matrix4x4<float> shadow_matrix;
            engine::multiply_matrix4x4_dispatched(light->shadow_texture_matrix, camera_matrix, shadow_matrix);
            auto const& columns = shadow_matrix.columns;
            environment[ENVIRONMENT_SHADOW_MATRIX_INDEX] = {.x = columns[0].x, .y = columns[1].x, .z = columns[2].x, .w = columns[3].x};
            environment[ENVIRONMENT_SHADOW_MATRIX_INDEX + 1] = {.x = columns[0].y, .y = columns[1].y, .z = columns[2].y, .w = columns[3].y};
            environment[ENVIRONMENT_SHADOW_MATRIX_INDEX + 2] = {.x = columns[0].z, .y = columns[1].z, .z = columns[2].z, .w = columns[3].z};
            environment[ENVIRONMENT_SHADOW_MATRIX_INDEX + 3] = {.x = columns[0].w, .y = columns[1].w, .z = columns[2].w, .w = columns[3].w};
        }
        transformed.write_corner_points(std::span(environment).subspan<ENVIRONMENT_FRUSTUM_POINTS_INDEX, 8>());
        engine::submit_index_slice(volume->input_layout.get(), &volume->index_slice, nullptr, 0);
        volume->shader->flush_if_pending(context);
        rendered = true;
    }
    if (!rendered) {
        return;
    }
    engine::release_global_textures(SHADOW_MAP_TEXTURE_SLOT, SPOT_TEXTURE_SLOT_COUNT);
}

void ParkLoadedListener::render_spot_lights(engine::RendererContext* context, engine::ViewState* view_state, std::uint32_t pass, float fog_density) {
    auto const& pass_volumes = volumes[pass];
    for (std::size_t index = 0; index < ParkLoadedListener::light_bucket_count; ++index) {
        auto& bucket = light_buckets[index];
        if (bucket.empty()) {
            continue;
        }
        auto const& volume = pass_volumes[index];
        if (volume.shader == nullptr) {
            continue;
        }
        render_spot_light_volumes(fog_density, context, view_state, &bucket, &volume, static_cast<SpotVolumeVariant>(index));
    }
}

namespace {
using engine::JobState;

constexpr std::uint64_t VOLUME_VARIANT_COUNT = 8;

constexpr std::uint64_t volume_variant_shadow_bit = 0x100;

constexpr std::uint64_t volume_variant_cookie_bit = 0x10000;

constexpr std::uint64_t VOLUME_PROGRESS_TOTAL = 0x10;
}

void ParkLoadedListener::park_loaded(JobState& job, Park* park) {
    create_shaders(job);
    if (park != nullptr) {
        engine::Renderer::instance()->create_shader_pipelines(job);
    }
}

void ParkLoadedListener::create_shaders(JobState& job) {
    auto* const helper = this;
    if (helper->shaders_created) {
        return;
    }
    auto outer_step = job.begin_progress_step(0x13);
    outer_step.set(VOLUME_PROGRESS_TOTAL, "Loading Shaders");
    {
        auto inner_step = job.begin_progress_step(VOLUME_PROGRESS_TOTAL);
        for (std::uint64_t variant = 0; variant < VOLUME_VARIANT_COUNT; ++variant) {
            inner_step.set(1, nullptr);
            auto const flags = ((variant << 14) & volume_variant_cookie_bit) |
                               ((variant << 7) & volume_variant_shadow_bit) | (variant & 1);
            if (helper->volumes[0][variant].shader == nullptr) {
                create_spot_volume_shader(job, flags, 0, &helper->volumes[0][variant]);
            }
            inner_step.set(1, nullptr);
            if (helper->volumes[1][variant].shader == nullptr) {
                create_spot_volume_shader(job, flags, 1, &helper->volumes[1][variant]);
            }
        }
    }
    outer_step.set(1, nullptr);
    helper->create_god_ray_shaders(job);
    outer_step.set(1, nullptr);
    if (helper->blend_over_main_shader == nullptr) {
        engine::create_render_state_shader(helper->blend_over_main_shader, job, "base:data/shaders/spotvolume/blendovermain.nlrp", "Failed to create render state");
    }
    outer_step.set(1, nullptr);
    if (helper->compute_edge_texture_shader == nullptr) {
        engine::create_render_state_shader(helper->compute_edge_texture_shader, job, "base:data/shaders/spotvolume/computeedgetex.nlrp", "Failed to create render state",
                                                   [](engine::ShaderDefineSet& defines) { defines.geometry.define("USE_FULLSCREENQUAD_CODE"); });
    }
    if (helper->compute_edge_texture_shader != nullptr) {
        helper->shaders_created = true;
    }
}
}
