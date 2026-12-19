#include "engine/autodesk/autodesk_model.hpp"

#include "engine/autodesk/autodesk_reader.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

namespace engine::autodesk {
void Mesh_3DS::set_face_count(std::int32_t count) {
    if (face_count == count) {
        return;
    }
    face_count = count;
    if (count < 1) {
        faces.reset();
        return;
    }
    faces.reset(new Face_3DS[static_cast<std::uint32_t>(count)]);
}

void Mesh_3DS::set_vertex_count(std::int32_t count) {
    if (vertex_count == count) {
        return;
    }
    vertex_count = count;
    if (count < 1) {
        vertices.reset();
        return;
    }
    vertices.reset(new Vertex_3DS[static_cast<std::uint32_t>(count)]);
}

void Mesh_3DS::set_matrix(Matrix4x4<float> const& transformation) {
    matrix = transformation;
    auto const& columns = transformation.columns;
    Vector3<float> const first_axis = {.x = columns[0].x, .y = columns[0].y, .z = columns[0].z};
    Vector3<float> const second_axis = {.x = columns[1].x, .y = columns[1].y, .z = columns[1].z};
    Vector3<float> normal;
    cross_dispatched(first_axis, second_axis, normal);
    Vector3<float> const third_axis = {.x = columns[2].x, .y = columns[2].y, .z = columns[2].z};
    mirrored = dot(normal, third_axis) < 0.0f;
}
}
