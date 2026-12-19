#include "engine/matrix_decomposition.hpp"

#include <cmath>

namespace engine {

namespace {


float column_length(Vector4<float> const& column) {
    return std::sqrt(column.z * column.z + (column.x * column.x + column.y * column.y));
}

void normalize_column(Vector4<float>& column, float length) {
    if (!(std::fabs(length) >= 0x1p-22f)) {
        return;
    }
    column.x = column.x / length;
    column.y = column.y / length;
    column.z = column.z / length;
}

}

void decompose_matrix4x4(Matrix4x4<float> const& matrix, Quaternion<float>& rotation, Vector3<float>& scale, Vector3<float>& translation) {
    auto const& translation_column = matrix.columns[3];
    translation.x = translation_column.x;
    translation.y = translation_column.y;
    translation.z = translation_column.z;
    scale.x = column_length(matrix.columns[0]);
    scale.y = column_length(matrix.columns[1]);
    scale.z = column_length(matrix.columns[2]);
    auto rotation_matrix = matrix;
    rotation_matrix.columns[0].w = 0.0f;
    rotation_matrix.columns[1].w = 0.0f;
    rotation_matrix.columns[2].w = 0.0f;
    rotation_matrix.columns[3] = {.x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f};
    normalize_column(rotation_matrix.columns[0], scale.x);
    normalize_column(rotation_matrix.columns[1], scale.y);
    normalize_column(rotation_matrix.columns[2], scale.z);
    rotation.set_from_matrix4x4(rotation_matrix);
}

void compose_matrix4x4(Quaternion<float> const& rotation, Vector3<float> const& scale, Vector3<float> const& translation, Matrix4x4<float>& matrix) {
    Vector3<float> first;
    Vector3<float> second;
    Vector3<float> third;
    if (rotation.x != 0 || rotation.y != 0 || rotation.z != 0 || rotation.w != 0) {
        rotation.to_matrix4x4(matrix);
        first = {.x = matrix.columns[0].x, .y = matrix.columns[0].y, .z = matrix.columns[0].z};
        second = {.x = matrix.columns[1].x, .y = matrix.columns[1].y, .z = matrix.columns[1].z};
        third = {.x = matrix.columns[2].x, .y = matrix.columns[2].y, .z = matrix.columns[2].z};
    } else {
        matrix.columns[0] = {.x = 1.0f, .y = 0, .z = 0, .w = 0};
        matrix.columns[1] = {.x = 0, .y = 1.0f, .z = 0, .w = 0};
        matrix.columns[2] = {.x = 0, .y = 0, .z = 1.0f, .w = 0};
        matrix.columns[3] = {.x = 0, .y = 0, .z = 0, .w = 1.0f};
        first = {.x = 1.0f, .y = 0, .z = 0};
        second = {.x = 0, .y = 1.0f, .z = 0};
        third = {.x = 0, .y = 0, .z = 1.0f};
    }
    matrix.columns[0].x = first.x * scale.x;
    matrix.columns[0].y = first.y * scale.x;
    matrix.columns[0].z = scale.x * first.z;
    matrix.columns[1].x = second.x * scale.y;
    matrix.columns[1].y = second.y * scale.y;
    matrix.columns[1].z = scale.y * second.z;
    matrix.columns[2].x = third.x * scale.z;
    matrix.columns[2].y = third.y * scale.z;
    matrix.columns[2].z = scale.z * third.z;
    matrix.columns[3].x = translation.x;
    matrix.columns[3].y = translation.y;
    matrix.columns[3].z = translation.z;
}

}
