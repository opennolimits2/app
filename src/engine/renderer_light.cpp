#include "engine/renderer.hpp"

#include "engine/engine_initialization.hpp"
#include "engine/engine_shutdown.hpp"
#include "engine/light.hpp"
#include "engine/program_environment.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace engine {
RendererLight::RendererLight() {
    reset_light(*this);
    texture_slot_index = -1;
}

RendererLight::RendererLight(RendererLight&& other) noexcept
    : position(other.position), transformed_position(other.transformed_position), color(other.color), attenuation(other.attenuation),
      spot_direction(other.spot_direction), transformed_spot_direction(other.transformed_spot_direction),
      range_parameters(other.range_parameters),transformation(other.transformation),
      texture(std::exchange(other.texture, {})), spot_cutoff(other.spot_cutoff), texture_slot_index(other.texture_slot_index),
      dirty_bits(other.dirty_bits), state_bits(other.state_bits) {
}

void RendererLight::assign(RendererLight const& other) {
    position = other.position;
    transformed_position = other.transformed_position;
    color = other.color;
    attenuation = other.attenuation;
    range_parameters = other.range_parameters;
    spot_direction = other.spot_direction;
    transformed_spot_direction = other.transformed_spot_direction;
    transformation = other.transformation;
    if (other.texture != texture) {
        if (texture != nullptr) {
            if (auto& bound = bound_light_texture(); bound == texture) {
                bound.reset();
            }
            texture.reset();
        }
        texture = other.texture;
    }
    spot_cutoff = other.spot_cutoff;
    texture_slot_index = other.texture_slot_index;
    dirty_bits = other.dirty_bits;
    state_bits = other.state_bits;
}

void RendererLight::update_spot(LightEntity const& light, Matrix4x4<float> const& model_view) {
    auto const& size = light.size;
    auto bits = state_bits;
    if (!has_flag(bits, LightStateBit::cone) || transformed_spot_direction.x != size.x || transformed_spot_direction.y != size.y ||
        transformed_spot_direction.z != size.z) {
        Vector3<float> rotated;
        rotate_vector_matrix4x4_dispatched(model_view, size, rotated);
        bits = state_bits | LightStateBit::cone;
        state_bits = bits;
        dirty_bits |= LightDirtyBit::cone;
        spot_direction.x = rotated.x;
        spot_direction.y = rotated.y;
        spot_direction.z = rotated.z;
        transformed_spot_direction.x = size.x;
        transformed_spot_direction.y = size.y;
        transformed_spot_direction.z = size.z;
    }
    auto const cone_angle = light.cone_angle_degrees;
    if (!has_flag(bits, LightStateBit::cutoff) || spot_cutoff != cone_angle) {
        bits |= LightStateBit::cutoff;
        state_bits = bits;
        dirty_bits |= LightDirtyBit::cutoff;
        spot_cutoff = cone_angle;
        spot_direction.w = light.cone_cosine;
        transformed_spot_direction.w = light.cone_cosine;
    }
    auto const cone = light.cone;
    if (!has_flag(bits, LightStateBit::attenuation_w) || attenuation.w != cone) {
        bits |= LightStateBit::attenuation_w;
        state_bits = bits;
        dirty_bits |= LightDirtyBit::attenuation_w;
        attenuation.w = cone;
    }
    if (!has_flag(bits, LightStateBit::parameter_w) || range_parameters.w != cone) {
        dirty_bits |= LightDirtyBit::parameter_w;
        state_bits = bits | LightStateBit::parameter_w;
        range_parameters.w = cone;
    }
}

RendererLight::~RendererLight() {
    if (texture == nullptr) {
        return;
    }
    if (auto& bound = bound_light_texture(); bound == texture) {
        bound.reset();
    }
}
}
