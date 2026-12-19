#include "engine/vertex_quad_frame.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace engine {
namespace {
constexpr std::array<std::array<std::int32_t, 2>, 4> QUAD_EDGES = {{{0, 1}, {1, 3}, {3, 2}, {2, 0}}};
}

void VertexQuadFrame::compute(std::int32_t source_index, VertexQuad const& quad) {
    auto const& positions = quad.positions;
    auto const& indices = quad.indices;
    auto const first_length = squared_distance(positions[0], positions[1]);
    auto const second_length = squared_distance(positions[1], positions[3]);
    auto const third_length = squared_distance(positions[3], positions[2]);
    auto const fourth_length = squared_distance(positions[2], positions[0]);
    auto const second_is_shorter = second_length < first_length;
    auto const shortest_of_two = second_is_shorter ? second_length : first_length;
    auto const third_is_not_shorter = !(third_length < shortest_of_two);
    auto const shortest_of_three = third_length < shortest_of_two ? third_length : shortest_of_two;
    auto const odd_edges = (fourth_length < shortest_of_three) || (third_is_not_shorter && second_is_shorter);
    auto const& near_edge = QUAD_EDGES[odd_edges ? 1 : 0];
    auto const& far_edge = QUAD_EDGES[odd_edges ? 3 : 2];
    auto const& near_first = positions[near_edge[0]];
    auto const& near_second = positions[near_edge[1]];
    auto const& far_first = positions[far_edge[0]];
    auto const& far_second = positions[far_edge[1]];
    Vector3<float> const near_middle = {
        .x = (near_first.x + near_second.x) * 0.5f,
        .y = (near_first.y + near_second.y) * 0.5f,
        .z = (near_first.z + near_second.z) * 0.5f,
    };
    Vector3<float> const far_middle = {
        .x = (far_first.x + far_second.x) * 0.5f,
        .y = (far_first.y + far_second.y) * 0.5f,
        .z = (far_first.z + far_second.z) * 0.5f,
    };
    auto const axis_x = far_middle.x - near_middle.x;
    auto const axis_y = far_middle.y - near_middle.y;
    auto const axis_z = far_middle.z - near_middle.z;
    auto const axis_length = std::sqrt(axis_x * axis_x + axis_y * axis_y + axis_z * axis_z);
    if (axis_length < 0x1p-22f) {
        major_axis = {};
    } else {
        auto const inverse_length = 1.0f / axis_length;
        major_axis = {.x = axis_x * inverse_length, .y = axis_y * inverse_length, .z = axis_z * inverse_length};
    }
    std::int32_t corner_index = 0;
    bool not_third_or_fourth = true;
    if (indices[0] == source_index) {
        corner_index = 0;
    } else if (indices[1] == source_index) {
        corner_index = 1;
    } else if (indices[2] == source_index) {
        corner_index = 2;
        not_third_or_fourth = false;
    } else {
        corner_index = indices[3] == source_index ? 3 : 0;
        not_third_or_fourth = indices[3] != source_index;
    }
    auto const on_near_edge = corner_index == near_edge[0] || corner_index == near_edge[1];
    auto const& middle = on_near_edge ? near_middle : far_middle;
    major_offset = major_axis.y * (middle.y - quad.center.y);
    major_offset = (middle.x - quad.center.x) * major_axis.x + major_offset;
    major_offset = (middle.z - quad.center.z) * major_axis.z + major_offset;
    auto const& vertex = positions[corner_index];
    auto const offset_x = vertex.x - middle.x;
    auto const offset_y = vertex.y - middle.y;
    auto const offset_z = vertex.z - middle.z;
    minor_length = std::sqrt(offset_x * offset_x + offset_y * offset_y + offset_z * offset_z);
    if (minor_length < 0x1p-22f) {
        minor_axis = {};
    } else {
        auto const inverse_length = 1.0f / minor_length;
        minor_axis = {.x = offset_x * inverse_length, .y = offset_y * inverse_length, .z = offset_z * inverse_length};
    }
    auto const negate = odd_edges ? !not_third_or_fourth : (corner_index & 1) != 0;
    if (negate) {
        minor_length = -minor_length;
        minor_axis = {.x = -minor_axis.x, .y = -minor_axis.y, .z = -minor_axis.z};
    }
}
}
