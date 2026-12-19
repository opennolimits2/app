#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/cylinder.hpp"

#include <cstdint>

namespace engine {

constexpr float small_magnitude_bound = 0x1p-22f;

float squared_distance_to_segment(Vector3<float> const& point, Vector3<float> const& start, Vector3<float> const& direction, float& parameter);

double squared_distance_to_segment(Vector3<double> const& point, Vector3<double> const& start, Vector3<double> const& direction, double& parameter);

bool triangle_contains_point(Vector3<float> const& first, Vector3<float> const& second, Vector3<float> const& third, Vector3<float> const& point);

bool clip_segment_to_planes(Vector3<float> const* from, Vector3<float> const* to, Plane<float> const* planes, std::uint32_t plane_count,
                            Vector3<float>* clipped_from, Vector3<float>* clipped_to);

float squared_distance_between_line_and_clamped_line(Vector3<float> const* first_origin, Vector3<float> const* first_direction,
                                                     Vector3<float> const* second_origin, Vector3<float> const* second_direction, float limit,
                                                     float* first_parameter, float* second_parameter);

bool intersect_ray_with_plane(Vector3<float> const& origin, Vector3<float> const& direction, Plane<float> const& plane,
                              Vector3<float>& intersection, float* distance);

bool point_within_cylinder(Vector3<float> const* point, Vector3<float> const* base, Vector3<float> const* axis, float radius, float length);

std::int32_t intersect_line_cylinder(float radius, float extent, Vector3<float> const* origin, Vector3<float> const* direction,
                                     Vector3<float> const* axis_origin, Vector3<float> const* axis_direction, Vector3<float>* hits);

}
