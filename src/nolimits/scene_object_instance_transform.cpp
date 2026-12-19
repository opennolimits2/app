#include "nolimits/scene_object_instance.hpp"

#include "engine/job_state.hpp"
#include "engine/vector.hpp"

namespace nolimits {

float random_scale_factor(float noise, float spread) {
    if (!(spread > 0.0f)) {
        return 1.0f;
    }
    if (noise > 0.0f) {
        auto const product = noise * spread;
        return product + 1.0f;
    }
    if (!(noise < 0.0f)) {
        return 1.0f;
    }
    return 1.0f / (1.0f - noise * spread);
}

void compose_transform_frame(engine::Vector3<double> const& rotation, engine::Vector3<double> const& position, engine::Vector3<double> const& scale,
                             engine::Matrix4x3rm<double>& frame) {
    frame.rows[0] = {1.0, 0.0, 0.0, position.x};
    frame.rows[1] = {0.0, 1.0, 0.0, position.y};
    frame.rows[2] = {0.0, 0.0, 1.0, position.z};
    if (rotation.y != 0.0) {
        frame.rotate_locally_around_y(rotation.y);
    }
    if (rotation.x != 0.0) {
        frame.rotate_locally_around_x(rotation.x);
    }
    if (rotation.z != 0.0) {
        frame.rotate_locally_around_z(rotation.z);
    }
    if (scale.x == 1.0 && scale.y == 1.0 && scale.z == 1.0) {
        return;
    }
    for (auto& row : frame.rows) {
        row[0] = scale.x * row[0];
        row[1] = scale.y * row[1];
        row[2] = scale.z * row[2];
    }
}

void compose_instance_frame(engine::Vector3<float> const* rotation, engine::Vector3<float> const* translation, engine::Vector3<float> const* scale,
                            engine::Matrix4x3rm<float>* frame) {
    auto const translation_x = translation->x;
    auto const translation_y = translation->y;
    auto const translation_z = translation->z;
    frame->rows[0] = {1.0f, 0.0f, 0.0f, translation_x};
    frame->rows[1] = {0.0f, 1.0f, 0.0f, translation_y};
    frame->rows[2] = {0.0f, 0.0f, 1.0f, translation_z};
    if (rotation->y != 0) {
        frame->rotate_locally_around_y(rotation->y);
    }
    if (rotation->x != 0) {
        frame->rotate_locally_around_x(rotation->x);
    }
    if (rotation->z != 0) {
        frame->rotate_locally_around_z(rotation->z);
    }
    auto const scale_x = scale->x;
    auto const scale_y = scale->y;
    auto const scale_z = scale->z;
    if (scale_x == 1.0f && scale_y == 1.0f && scale_z == 1.0f) {
        return;
    }
    for (auto& row : frame->rows) {
        row[0] = scale_x * row[0];
        row[1] = scale_y * row[1];
    }
    for (auto& row : frame->rows) {
        row[2] = scale_z * row[2];
    }
}
}
