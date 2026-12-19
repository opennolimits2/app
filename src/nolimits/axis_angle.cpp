#include "nolimits/axis_angle.hpp"

#include "engine/matrix_decomposition.hpp"

namespace nolimits {
void AxisAngle::euler_rotation_to_axis_angle(float x, float y, float z) {
    engine::Matrix4x4<float> matrix;
    matrix.set_rotation_around_y(y);
    matrix.rotate_locally_around_x(x);
    matrix.rotate_locally_around_z(z);
    engine::Quaternion<float> quaternion;
    quaternion.set_from_matrix4x4(matrix);
    quaternion.to_axis_angle(axis, angle);
}
}
