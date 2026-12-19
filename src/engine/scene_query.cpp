#include "engine/scene_query.hpp"

#include "engine/collision_mesh.hpp"
#include "engine/material.hpp"
#include "engine/octree.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/standard_mesh.hpp"

#include <cstdint>

namespace engine {
SceneQuery::SceneQuery(float maximum_distance) {
    distance = maximum_distance;
    hit_index = -1;
    current_entity_id = 0;
    hit_entity_id = 0;
    hit_transform = Matrix4x3rm<float>::identity();
    hit_plane = {};
    transform = Matrix4x3rm<float>::identity();
    collision_geometry = nullptr;
    layer_mask = 0xffffffff;
    mode = SceneQueryMode{};
}

SceneQuery::~SceneQuery() = default;

void SceneQuery::reset(float maximum_distance) {
    distance = maximum_distance;
    hit_index = -1;
    current_entity_id = 0;
    hit_entity_id = 0;
    hit_object.reset();
    hit_transform = Matrix4x3rm<float>::identity();
    hit_plane = {};
    transform = Matrix4x3rm<float>::identity();
    collision_geometry = nullptr;
    layer_mask = 0xffffffff;
    mode = SceneQueryMode{};
}

bool query_scene(CollisionBox const* box, Vector3<float> const* direction, SceneQuery* query) {
    return scene_octree()->root->query_box(box, direction, query);
}

bool query_scene_ray(std::uint32_t layer_mask, SceneQueryMode const* mode, Ray const* ray) {
    auto mode_copy = *mode;
    return scene_octree()->root->query_ray(layer_mask, &mode_copy, ray);
}

bool query_scene_aligned(AlignedSweep const* sweep, SceneQuery* query) {
    return scene_octree()->root->query_sweep(sweep, query);
}

void SceneQuery::record_hit(std::uint32_t index, float time) {
    hit_index = static_cast<std::int32_t>(index);
    auto* const geometry = collision_geometry;
    if (geometry != hit_object.get()) {
        hit_object = IntrusivePointer<MeshBase>::retained(geometry);
    }
    hit_transform = transform;
    distance = time;
    hit_entity_id = current_entity_id;
}
}
