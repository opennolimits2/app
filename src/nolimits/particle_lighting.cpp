#include "nolimits/particle_lighting.hpp"

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bitmap_conversion.hpp"
#include "engine/engine.hpp"
#include "engine/frustum.hpp"
#include "engine/light.hpp"
#include "engine/light_bounding_object.hpp"
#include "engine/renderer.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "nolimits/engine_owned_instance.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_render_view.hpp"
#include "nolimits/renderer_objects.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::size_t SAMPLED_LIGHT_LIST_INDEX = 1;

constexpr std::size_t UNSORTED_SAMPLE_COUNT = 8;

constexpr std::uint16_t LIGHT_ENTRY_LIMIT = 8;

constexpr float DIRECTIONAL_SCALE = 0.692071f;

constexpr float HALF = 0.5f;

struct SampleDistanceLess {
    bool operator()(EngineOwnedLightSample const& left, EngineOwnedLightSample const& right) const {
        return left.distance_squared < right.distance_squared;
    }
};

float squared_distance_to_camera(engine::Vector3<float> const& position, engine::Vector3<float> const& camera) {
    auto const delta_x = position.x - camera.x;
    auto const square_x = delta_x * delta_x;
    auto const delta_y = position.y - camera.y;
    auto const square_y = delta_y * delta_y;
    auto const planar = square_x + square_y;
    auto const delta_z = position.z - camera.z;
    auto const square_z = delta_z * delta_z;
    return planar + square_z;
}

void fill_light_entry(EngineOwnedLightEntry& entry, engine::LightEntity const& light, float color_factor) {
    entry.position = light.direction;
    auto const range_squared = light.radius * light.radius;
    entry.inverse_squared_range = 15.0f / range_squared;
    entry.scaled_color.x = color_factor * light.color.x;
    entry.scaled_color.y = color_factor * light.color.y;
    entry.scaled_color.z = color_factor * light.color.z;
}

void fill_spot_direction(EngineOwnedLightEntry& entry, engine::LightEntity const& light) {
    entry.spot_direction = light.size;
    auto const x = entry.spot_direction.x;
    auto const y = entry.spot_direction.y;
    auto const z = entry.spot_direction.z;
    auto length_squared = y * y;
    length_squared = x * x + length_squared;
    length_squared = z * z + length_squared;
    auto const length = std::sqrt(length_squared);
    if (length < 0x1p-22f) {
        entry.spot_direction = {};
    } else {
        auto const inverse_length = 1.0f / length;
        entry.spot_direction.x = x * inverse_length;
        entry.spot_direction.y = y * inverse_length;
        entry.spot_direction.z = z * inverse_length;
    }
    entry.spot_parameters = {.x = light.cone_cosine, .y = light.cone};
}
}

void ParticleLighting::add_directional_light(engine::LightEntity const& light) {
    auto const horizontal_x = light.direction.x * light.direction.x;
    auto const horizontal_z = light.direction.z * light.direction.z;
    auto const horizontal_squared = horizontal_x + horizontal_z;
    auto const length = std::sqrt(horizontal_squared) * DIRECTIONAL_SCALE;
    auto const term_x = length * light.color.x + light.secondary_color.x * HALF;
    directional_sum.x = directional_sum.x + term_x;
    auto const term_y = length * light.color.y + light.secondary_color.y * HALF;
    directional_sum.y = directional_sum.y + term_y;
    auto const term_z = length * light.color.z + light.secondary_color.z * HALF;
    directional_sum.z = directional_sum.z + term_z;
    secondary_color_sum.x = light.secondary_color.x + secondary_color_sum.x;
    secondary_color_sum.y = light.secondary_color.y + secondary_color_sum.y;
    secondary_color_sum.z = light.secondary_color.z + secondary_color_sum.z;
    directional_color = light.color;
    directional_direction = {.x = light.direction.x, .y = light.direction.y, .z = light.direction.z, .w = light.direction_w};
}

void ParticleLighting::rebuild_light_samples(engine::ViewState* view_state) {
    light_count = 0;
    samples.clear();
    for (auto const& entry : engine::light_entity_lists()[SAMPLED_LIGHT_LIST_INDEX]) {
        auto* const light = entry.get();
        if (!light->directional) {
            continue;
        }
        if (light->color.x == 0.0f && light->color.y == 0.0f && light->color.z == 0.0f) {
            continue;
        }
        if (light->type == engine::LightType::point || light->type == engine::LightType::spot) {
            if (light->cookie_texture != nullptr) {
                continue;
            }
            bool intersected = false;
            if (!light->bounding_object.intersects_frustum(&view_state->frustum, &intersected)) {
                continue;
            }
            samples.emplace_back(EngineOwnedLightSample{
                .light = light,
                .distance_squared = squared_distance_to_camera(light->direction, view_state->camera_position),
            });
            continue;
        }
        if (light->type != engine::LightType::directional) {
            continue;
        }
        samples.emplace_back(EngineOwnedLightSample{
            .light = light,
            .distance_squared = -1.0f,
        });
    }
    if (samples.size() <= UNSORTED_SAMPLE_COUNT) {
        return;
    }
    std::sort(samples.begin(), samples.end(), SampleDistanceLess{});
}

void ParticleLighting::queue_bounds(engine::ViewState* view_state, engine::AxisAlignedBoundingBox const* bounds) {
    if (samples_stale) {
        samples_stale = false;
        rebuild_light_samples(view_state);
    }
    directional_sum = {};
    secondary_color_sum = {};
    directional_color = {};
    directional_direction = {};
    light_count = 0;
    auto const intensity = engine::light_intensity_scale();
    auto* const last_sample = samples.data() + samples.size();
    auto const base_factor = intensity * DIRECTIONAL_SCALE;
    auto const point_factor = base_factor * 0.9f;
    auto const spot_factor = base_factor * 1.3f;
    for (auto* sample = samples.data(); sample != last_sample; ++sample) {
        auto& light = *sample->light;
        bool intersected = false;
        if (light.type == engine::LightType::spot) {
            if (!light.bounding_object.intersects_aligned_box(bounds, &intersected)) {
                continue;
            }
            auto& entry = entries[light_count];
            entry.spot = true;
            fill_light_entry(entry, light, spot_factor);
            fill_spot_direction(entry, light);
            light_count = static_cast<std::uint16_t>(light_count + 1);
            if (light_count == LIGHT_ENTRY_LIMIT) {
                return;
            }
        } else if (light.type == engine::LightType::point) {
            if (!light.bounding_object.intersects_aligned_box(bounds, &intersected)) {
                continue;
            }
            auto& entry = entries[light_count];
            entry.spot = false;
            fill_light_entry(entry, light, point_factor);
            light_count = static_cast<std::uint16_t>(light_count + 1);
            if (light_count == LIGHT_ENTRY_LIMIT) {
                return;
            }
        } else if (light.type == engine::LightType::directional) {
            add_directional_light(light);
        }
    }
}

namespace {
constexpr std::uint32_t BYTE_MASK = 0xff;
}

std::uint32_t ParticleLighting::lit_color(engine::Vector3<float> const* position, float exposure, std::int32_t alpha) const {
    auto const scale = exposure != 0.0f ? exposure + 1.0f : 1.0f;
    auto blue = directional_sum.z * scale;
    auto green = directional_sum.y * scale;
    auto red = directional_sum.x * scale;
    for (std::size_t index = 0; index != light_count; ++index) {
        auto const& entry = entries[index];
        auto const offset_x = position->x - entry.position.x;
        auto const offset_y = position->y - entry.position.y;
        auto const offset_z = position->z - entry.position.z;
        auto distance_squared = offset_y * offset_y;
        distance_squared = offset_x * offset_x + distance_squared;
        distance_squared = offset_z * offset_z + distance_squared;
        float factor;
        if (!entry.spot) {
            auto const attenuation = distance_squared * entry.inverse_squared_range + 1.0f;
            factor = 1.0f / attenuation;
        } else {
            auto const distance = std::sqrt(distance_squared);
            auto unit_x = 0.0f;
            auto unit_y = 0.0f;
            auto unit_z = 0.0f;
            auto reported_distance = 0.0f;
            if (!(distance < 0x1p-22f)) {
                auto const reciprocal = 1.0f / distance;
                unit_x = offset_x * reciprocal;
                unit_y = offset_y * reciprocal;
                unit_z = offset_z * reciprocal;
                reported_distance = distance;
            }
            auto const weighted_y = unit_y * entry.spot_direction.y;
            auto cosine = unit_x * entry.spot_direction.x + weighted_y;
            cosine = unit_z * entry.spot_direction.z + cosine;
            if (!(cosine > 0.0f)) {
                continue;
            }
            if (!(cosine >= entry.spot_parameters.x)) {
                continue;
            }
            auto const reported_squared = reported_distance * reported_distance;
            auto const attenuation = reported_squared * entry.inverse_squared_range + 1.0f;
            auto const falloff = 1.0f / attenuation;
            factor = falloff * std::pow(cosine, entry.spot_parameters.y);
        }
        red = factor * entry.scaled_color.x + red;
        green = factor * entry.scaled_color.y + green;
        blue = factor * entry.scaled_color.z + blue;
    }
    auto const red_byte = static_cast<std::uint32_t>(engine::BitmapConversion::linear_to_srgb_byte(red));
    auto const green_byte = static_cast<std::uint32_t>(engine::BitmapConversion::linear_to_srgb_byte(green));
    auto const blue_byte = static_cast<std::uint32_t>(engine::BitmapConversion::linear_to_srgb_byte(blue));
    auto const alpha_byte = static_cast<std::uint32_t>(alpha) & BYTE_MASK;
    return red_byte | (alpha_byte << 24u) | (green_byte << 8u) | (blue_byte << 16u);
}
}
