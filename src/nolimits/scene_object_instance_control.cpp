#include "nolimits/scene_object_instance_control.hpp"

#include "engine/matrix_decomposition.hpp"

namespace nolimits {
void compose_scene_object_matrix(engine::Vector3<float> const& rotation, engine::Vector3<float> const& translation, engine::Vector3<float> const& scale,
                                 engine::Matrix4x4<float>& matrix) {
    auto& columns = matrix.columns;
    columns[3].x = translation.x;
    columns[3].y = translation.y;
    columns[3].z = translation.z;
    columns[0] = {.x = 1, .y = 0, .z = 0, .w = 0};
    columns[1] = {.x = 0, .y = 1, .z = 0, .w = 0};
    columns[2] = {.x = 0, .y = 0, .z = 1, .w = 0};
    columns[3].w = 1;
    if (rotation.y != 0) {
        matrix.rotate_locally_around_y(rotation.y);
    }
    if (rotation.x != 0) {
        matrix.rotate_locally_around_x(rotation.x);
    }
    if (rotation.z != 0) {
        matrix.rotate_locally_around_z(rotation.z);
    }
    if (scale.x == 1 && scale.y == 1 && scale.z == 1) {
        return;
    }
    columns[0].x = columns[0].x * scale.x;
    columns[0].y = columns[0].y * scale.x;
    columns[0].z = columns[0].z * scale.x;
    columns[1].x = columns[1].x * scale.y;
    columns[1].y = columns[1].y * scale.y;
    columns[1].z = scale.y * columns[1].z;
    columns[2].x = columns[2].x * scale.z;
    columns[2].y = columns[2].y * scale.z;
    columns[2].z = scale.z * columns[2].z;
}
}
