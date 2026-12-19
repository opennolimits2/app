#include "engine/triangle_split.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
constexpr float CROSSING_THRESHOLD = -0x1p-22f;
constexpr float COPLANAR_THRESHOLD = 0x1p-22f;
}

void TriangleSplit::split_along_edge(std::uint32_t first, std::uint32_t second, std::uint32_t third, float first_distance, float second_distance,
                                     float third_distance) {
    new_vertex_count = 0;
    first_face_count = 0;
    auto const edge_fraction = first_distance / (first_distance - second_distance);
    weights[0][second] = edge_fraction;
    weights[0][first] = 1.0f - edge_fraction;
    weights[0][third] = 0.0f;
    auto const first_index = static_cast<std::int32_t>(first);
    auto const second_index = static_cast<std::int32_t>(second);
    auto const third_index = static_cast<std::int32_t>(third);
    if (first_distance > 0.0f) {
        if (third_distance > 0.0f) {
            auto const remaining_edge = second_distance - third_distance;
            if (remaining_edge == 0.0f) {
                new_vertex_count = 1;
                faces[0].vertices = {3, third_index, first_index};
                first_face_count = 1;
                faces[1].vertices = {3, second_index, third_index};
                second_face_count = 1;
                return;
            }
            weights[1][first] = 0.0f;
            auto const fraction = second_distance / remaining_edge;
            weights[1][third] = fraction;
            weights[1][second] = 1.0f - fraction;
            new_vertex_count = 2;
            faces[0].vertices = {3, 4, third_index};
            faces[1].vertices = {3, third_index, first_index};
            first_face_count = 2;
            faces[2].vertices = {3, second_index, 4};
            second_face_count = 1;
            return;
        }
        auto const fraction = first_distance / (first_distance - third_distance);
        weights[1][third] = fraction;
        weights[1][second] = 0.0f;
        weights[1][first] = 1.0f - weights[1][third];
        new_vertex_count = 2;
        faces[0].vertices = {3, 4, first_index};
        first_face_count = 1;
        faces[1].vertices = {3, second_index, third_index};
        faces[2].vertices = {4, 3, third_index};
        second_face_count = 2;
        return;
    }
    if (third_distance > 0.0f) {
        auto const fraction = first_distance / (first_distance - third_distance);
        weights[1][third] = fraction;
        weights[1][second] = 0.0f;
        weights[1][first] = 1.0f - weights[1][third];
        new_vertex_count = 2;
        faces[0].vertices = {3, third_index, 4};
        faces[1].vertices = {3, second_index, third_index};
        first_face_count = 2;
        faces[2].vertices = {first_index, 3, 4};
        second_face_count = 1;
        return;
    }
    auto const remaining_edge = second_distance - third_distance;
    if (remaining_edge == 0.0f) {
        faces[0].vertices = {first_index, second_index, third_index};
        second_face_count = 1;
        return;
    }
    weights[1][first] = 0.0f;
    auto const fraction = second_distance / remaining_edge;
    weights[1][third] = fraction;
    weights[1][second] = 1.0f - fraction;
    new_vertex_count = 2;
    faces[0].vertices = {3, second_index, 4};
    first_face_count = 1;
    faces[1].vertices = {first_index, 3, 4};
    faces[2].vertices = {first_index, 4, third_index};
    second_face_count = 2;
}

namespace {
float signed_distance(Plane<float> const& plane, Vector3<float> const& point) {
    auto const weighted = plane.normal.x * point.x + plane.normal.y * point.y + plane.normal.z * point.z;
    return weighted + plane.offset;
}
}

void TriangleSplit::split_triangle_by_plane(Vector3<float> const& first, Vector3<float> const& second, Vector3<float> const& third,
                                            Plane<float> const& plane) {
    auto const first_distance = signed_distance(plane, first);
    auto const second_distance = signed_distance(plane, second);
    auto const third_distance = signed_distance(plane, third);
    if (first_distance * second_distance <= CROSSING_THRESHOLD) {
        split_along_edge(0, 1, 2, first_distance, second_distance, third_distance);
        return;
    }
    if (first_distance * third_distance <= CROSSING_THRESHOLD) {
        split_along_edge(2, 0, 1, third_distance, first_distance, second_distance);
        return;
    }
    if (second_distance * third_distance <= CROSSING_THRESHOLD) {
        split_along_edge(1, 2, 0, second_distance, third_distance, first_distance);
        return;
    }
    new_vertex_count = 0;
    faces[0].vertices = {0, 1, 2};
    auto const all_behind =
        !(first_distance >= COPLANAR_THRESHOLD) && !(second_distance >= COPLANAR_THRESHOLD) && !(third_distance >= COPLANAR_THRESHOLD);
    first_face_count = all_behind ? 0 : 1;
    second_face_count = all_behind ? 1 : 0;
}
}
