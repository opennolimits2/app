#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/collision_mesh.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

struct CollisionRayVisitor {
    AcceptCollisionRayHit accepts_hit;
    void* context;
    SceneQueryMode mode;
};

bool projected_point_in_triangle(Vector3<float> const* first, Vector3<float> const* second, Vector3<float> const* third,
                                 Vector3<float> const* point, double const* plane);

bool interpolate_triangle_attributes(Vector3<float> const* first, Vector3<float> const* second, Vector3<float> const* third,
                                     Vector3<float> const* normal, Vector3<float> const* point, std::int32_t count, float const* first_values,
                                     float const* second_values, float const* third_values, float* result);

bool trace_ray_triangle(Vector3<float> const* origin, Vector3<float> const* direction, Vector3<float> const* first, Vector3<float> const* second,
                        Vector3<float> const* third, float* hit_time, Vector3<float>* hit_position, Plane<float>* hit_plane, float maximum_distance);

}
