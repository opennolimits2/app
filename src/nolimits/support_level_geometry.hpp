#pragma once

#include "engine/matrix.hpp"
#include "engine/quaternion.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/track_lod_mesh.hpp"

#include <cmath>
#include <math.h>

namespace nolimits {

inline engine::Matrix4x3rm<float> inverse_rotation_without_translation(engine::Matrix4x3rm<float> const& frame) {
    auto inverse = frame;
    inverse.transpose_rotation();
    inverse.rows[0][3] = 0;
    inverse.rows[1][3] = 0;
    inverse.rows[2][3] = 0;
    return inverse;
}

inline engine::Matrix4x3rm<float> axis_rotation(engine::Vector3<float> const& axis, float half_angle) {
    auto const sine = std::sin(half_angle);
    auto const cosine = std::cos(half_angle);
    engine::Quaternion<float> const rotation = {
        .x = axis.x * sine,
        .y = axis.y * sine,
        .z = sine * axis.z,
        .w = cosine,
    };
    engine::Matrix4x3rm<float> matrix;
    rotation.to_matrix(matrix);
    return matrix;
}

inline engine::Vector3<float> tilted_direction(engine::Matrix4x3rm<float> const& rotation, engine::Matrix4x3rm<float> const& inverse_frame_rotation,
                                             engine::Vector3<float> const& direction) {
    auto const rotated = rotation.rotate_vector(direction);
    return engine::normalized(inverse_frame_rotation.rotate_vector(rotated));
}

struct ScopedMaterialFace {
    engine::StandardFace face;

    ScopedMaterialFace() = default;

    explicit ScopedMaterialFace(engine::RefObject* material) {
        face.material = engine::IntrusivePointer<engine::RefObject>::retained(material);
    }
};

inline float profile_half_angle(float angle, bool rounded) {
    auto const offset = angle > 0.0f ? -engine::radians(90.0f) : engine::radians(90.0f);
    auto const selected = rounded ? offset : -0.0f;
    return (selected + angle) * 0.5f;
}

inline bool angle_skipped(float angle) {
    auto const unset = !(angle > 0.0f) && !(angle < 0.0f);
    return unset || !(std::fabs(angle) <= engine::radians(89.0f));
}

}
