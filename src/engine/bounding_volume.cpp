#include "engine/bounding_volume.hpp"

#include "engine/graph_tools.hpp"
#include "engine/linear_algebra.hpp"

namespace engine {

template <>
void Plane<double>::set_from_points(Vector3<double> const& first, Vector3<double> const& second, Vector3<double> const& third, bool normalize) {
    auto const first_edge = second - first;
    auto const second_edge = third - first;
    auto const x = first_edge.y * second_edge.z + second_edge.y * -first_edge.z;
    auto const z = first_edge.x * second_edge.y + second_edge.x * -first_edge.y;
    auto const y = first_edge.z * second_edge.x + second_edge.z * -first_edge.x;
    normal = {.x = x, .y = y, .z = z};
    if (normalize) {
        normal = normalized(normal);
    }
    auto const planar = normal.x * first.x + normal.y * first.y;
    offset = -normal.z * first.z - planar;
}

template <>
void Plane<float>::set_from_points(Vector3<float> const& first, Vector3<float> const& second, Vector3<float> const& third, bool normalize) {
    auto const first_edge = second - first;
    auto const second_edge = third - first;
    cross_dispatched(first_edge, second_edge, normal);
    if (normalize) {
        normal = normalized(normal);
    }
    offset = -normal.z * first.z - (normal.x * first.x + normal.y * first.y);
}
}
