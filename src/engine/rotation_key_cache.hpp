#pragma once

#include "engine/matrix.hpp"
#include "engine/quaternion.hpp"

namespace engine {
struct RotationKeyCache {
    Quaternion<float> rotation;
    Matrix4x3rm<float> matrix;
    double time = 0;
    double inverse_duration = 0;
    Quaternion<float> squad_from;
    Quaternion<float> squad_to;
    Quaternion<float> squad_from_control;
    Quaternion<float> squad_to_control;

    void set_squad_controls_to_rotation();
};
}
