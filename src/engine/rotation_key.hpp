#pragma once

#include "engine/quaternion.hpp"
#include "engine/vector.hpp"

namespace engine {

struct RotationKey {
    float angle = 0;
    Vector3<float> axis;
    Quaternion<float> rotation;

    void set(float key_angle, Vector3<float> const& key_axis);
    void set_from_rotation(Quaternion<float> const& key_rotation);
    void set_angle(float key_angle);
    void set_rotation_from_axis_and_angle(float key_angle);
    void set_rotation_from_axes(float about_x, float about_y, float about_z);
};

}
