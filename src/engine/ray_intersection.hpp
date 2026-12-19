#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/ray.hpp"
#include "engine/scene_query.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace engine {
struct RefObject;
struct GameObject;

struct RayIntersection {
    std::uint32_t layer_mask = 0;
    std::uint32_t variant_mask = 0;
    SceneQueryMode trace_flags{};
    float distance = 0;
    Vector3<float> hit_position;
    Plane<float> hit_plane;
    Matrix4x3rm<float> hit_world;
    std::int32_t hit_index = 0;
    IntrusivePointer<RefObject> first_object;
    IntrusivePointer<RefObject> second_object;

    explicit RayIntersection(float maximum_distance);
    void set_hit_objects(RefObject* first, RefObject* second);
    GameObject const* topmost_object() const;
    void reset(float maximum_distance);
};

bool intersect_scene(RayIntersection* intersection, Ray const* ray);
}
