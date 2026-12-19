#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/float_curve.hpp"
#include "engine/matrix.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/vector.hpp"
#include "nolimits/engine_owned_part.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct MeshBase;
}

namespace nolimits {
struct EngineOwnedTransformOwner {
    engine::MeshBase* mesh;
    engine::Matrix4x3rm<float> transform;
};

struct EngineOwnedBoundsHolder {
    engine::OrientedBoundingBox box;
};

struct EngineOwnedParticlePool {
    EngineOwnedParticleLink free_list;
    std::vector<std::unique_ptr<EngineOwnedParticle[]>> blocks;

    EngineOwnedParticle* acquire_particle();
};

enum class EngineOwnedEmissionShape {
    point,
    box,
    sphere,
};

struct EngineOwnedInstanceElement {
    EngineOwnedTransformOwner* transform_owner;
    std::array<EngineOwnedPart*, 4> parts;
    std::int32_t part_count;
    std::uint32_t emission_count;
    engine::LinearCongruentialRandom48 random;
    engine::Vector3<float> position;
    engine::Vector3<float> wind;
    float drag;
    float lifetime_minimum;
    float lifetime_maximum;
    float start_delay;
    float emission_rate;
    float emission_interval;
    engine::FloatCurve speed_curve;
    std::array<float, 6> velocity_range;
    float extent_x;
    float extent_y;
    float extent_z;
    bool normalize_direction;
    bool velocity_from_angles;
    EngineOwnedEmissionShape shape;
    EngineOwnedInstanceElement* next;
    EngineOwnedParticlePool* particle_pool;
    EngineOwnedParticleLink particle_list;
    float emission_timer;
};

struct EngineOwnedInstance {
    EngineOwnedInstanceElement* first_element;
    EngineOwnedBoundsHolder* bounds_holder;
    engine::AxisAlignedBoundingBox axis_aligned_bounds;
    float maximum_distance;
    float bounding_radius;
    std::uint32_t last_frame;
    bool bounds_test_enabled;
    bool update_requires_recent_frame;
    bool visible;
    bool emits_particles;
};

EngineOwnedParticle* spawn_engine_owned_particle(EngineOwnedInstanceElement* element, std::uint32_t index);
void update_engine_owned_object(std::vector<std::weak_ptr<void>> const& entries, float seconds);
}
