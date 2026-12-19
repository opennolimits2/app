#pragma once

#include "engine/color_gradient.hpp"
#include "engine/float_curve.hpp"
#include "engine/matrix.hpp"
#include "engine/pool_block_budget.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/vector.hpp"
#include "engine/vector2_curve.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct Shader;
}

namespace nolimits {
struct EngineOwnedMaterial {
    engine::Shader* shader;
};

struct EngineOwnedParticleSlot {
    std::int32_t frame;
    float last_age;
    float rotation_speed;
    float size_x;
    float size_y;
    float rotation;
};

struct EngineOwnedInstanceElement;
struct EngineOwnedParticle;

struct EngineOwnedParticleLink {
    EngineOwnedParticleLink* previous;
    EngineOwnedParticle* next;
};

struct EngineOwnedParticle : EngineOwnedParticleLink {
    EngineOwnedParticleLink* pool;
    float age;
    float lifetime;
    float inverse_lifetime;
    engine::Vector3<float> motion;
    engine::Vector3<float> position;
    engine::Vector3<float> velocity;
    std::uint32_t group;
    std::array<std::uint8_t, 0x4> slot_initialized;
    std::array<EngineOwnedParticleSlot, 4> slots;

    engine::Matrix4x3rm<float> velocity_aligned_orientation(engine::Matrix4x3rm<float> const& orientation) const;
    bool update_engine_owned_particle(float seconds, EngineOwnedInstanceElement const* element);
    void add_scaled_point(engine::Vector3<float> const& point, float radius);
};

enum class ParticleFrameMode {
    single_frame,
    random_of_4,
    random_of_16,
};

struct EngineOwnedPart {
    EngineOwnedMaterial* material;
    engine::PoolBlockBudget budget;
    engine::FloatCurve alpha_curve;
    engine::Vector2Curve size_curve;
    engine::FloatCurve rotation_speed_curve;
    engine::FloatCurve rotation_curve;
    engine::ColorGradient color_gradient;
    std::int32_t slot_index;
    engine::LinearCongruentialRandom48 random;
    std::uint32_t first_group;
    std::uint32_t last_group;
    float rotation_speed_minimum;
    float rotation_speed_maximum;
    float size_x_minimum;
    float size_y_minimum;
    float size_x_maximum;
    float size_y_maximum;
    float pivot_x;
    float pivot_y;
    ParticleFrameMode frame_mode;
    bool velocity_aligned;
};

}
