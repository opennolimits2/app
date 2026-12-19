#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/track_attachment.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct BoltInstance;
struct BoltPlacementOptions;

struct GameObjectRegistrationTarget {
    Track const* track_host;
    std::vector<engine::IntrusivePointer<engine::Entity>>* render_entities;
    std::vector<engine::IntrusivePointer<engine::GameObject>>* children;
    engine::GameObject* parent;

    bool receives_objects() const;
    void register_spawned_object(engine::GameObject* object);
    void spawn_bolt_or_nut(engine::JobState* context, PathTable* style, engine::Matrix4x3rm<float> const* matrix, std::int32_t type,
                           std::uint32_t const* render_layers, float sky_light_factor);
    void place_bolt_or_nut(engine::JobState* context, PathTable* style, engine::Matrix4x3rm<float> const* matrix, engine::Vector3<float> const* position,
                           std::int32_t type, std::uint32_t const* render_layers, float spread, float sky_light_factor);
    void place_bolt_instances(std::vector<BoltInstance> const* instances, engine::JobState* job_state, PathTable* table,
                              std::uint32_t const* render_layers, engine::Matrix4x3rm<float> const* frame, BoltPlacementOptions const* options,
                              engine::Vector3<float> const* scale, float distance_scale, float size_scale);
};
}
