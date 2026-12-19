#include "nolimits/scene_object_instance_control.hpp"

#include <cmath>

namespace nolimits {

namespace {

constexpr auto MINIMUM_AXIS_LENGTH = 0x1p-22f;

}

void decompose_scene_object_matrix(engine::Matrix4x3rm<float> const& matrix, engine::Vector3<float>& rotation, engine::Vector3<float>& translation,
                                   engine::Vector3<float>& scales) {
    auto const& rows = matrix.rows;
    auto const first_length = std::sqrt(rows[0][0] * rows[0][0] + rows[1][0] * rows[1][0] + rows[2][0] * rows[2][0]);
    auto first_scale = 0.0f;
    auto first_second_component = 0.0f;
    if (!(first_length < MINIMUM_AXIS_LENGTH)) {
        auto const inverse = 1.0f / first_length;
        first_second_component = rows[1][0] * inverse;
        first_scale = first_length;
    }
    auto const second_length = std::sqrt(rows[0][1] * rows[0][1] + rows[1][1] * rows[1][1] + rows[2][1] * rows[2][1]);
    auto second_first_component = 0.0f;
    auto second_second_component = 0.0f;
    auto second_third_component = 0.0f;
    auto second_scale = 0.0f;
    if (!(second_length < MINIMUM_AXIS_LENGTH)) {
        auto const inverse = 1.0f / second_length;
        second_first_component = rows[0][1] * inverse;
        second_second_component = rows[1][1] * inverse;
        second_third_component = rows[2][1] * inverse;
        second_scale = second_length;
    }
    scales.x = first_scale;
    scales.y = second_scale;
    auto const third_length = std::sqrt(rows[0][2] * rows[0][2] + rows[1][2] * rows[1][2] + rows[2][2] * rows[2][2]);
    if (third_length < MINIMUM_AXIS_LENGTH) {
        scales.z = 0.0f;
        rotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    } else {
        scales.z = third_length;
        if (!(first_scale >= MINIMUM_AXIS_LENGTH) || !(second_scale >= MINIMUM_AXIS_LENGTH) || !(third_length >= MINIMUM_AXIS_LENGTH)) {
            rotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
        } else {
            auto const inverse = 1.0f / third_length;
            auto const third_first_component = rows[0][2] * inverse;
            auto const third_third_component = rows[2][2] * inverse;
            auto const third_second_component = rows[1][2] * inverse;
            auto const negated_second_component = -(rows[1][2] * inverse);
            float pitch;
            float yaw;
            float roll;
            if (std::fabs(third_second_component) < 1.0f) {
                pitch = std::asin(negated_second_component);
                if (std::cos(pitch) > 0.0f) {
                    yaw = std::atan2(third_first_component, third_third_component);
                    roll = std::atan2(first_second_component, second_second_component);
                } else {
                    yaw = std::atan2(-third_first_component, -third_third_component);
                    roll = std::atan2(-first_second_component, -second_second_component);
                }
            } else {
                auto const first_square = third_first_component * third_first_component;
                auto const second_square = third_third_component * third_third_component;
                auto const horizontal_length = std::sqrt(first_square + second_square);
                pitch = std::atan2(negated_second_component, horizontal_length);
                if (!(pitch < 0.0f)) {
                    yaw = std::atan2(second_first_component, second_third_component);
                } else {
                    yaw = std::atan2(-second_first_component, -second_third_component);
                }
                roll = 0.0f;
            }
            rotation = {.x = pitch, .y = yaw, .z = roll};
        }
    }
    translation = {.x = rows[0][3], .y = rows[1][3], .z = rows[2][3]};
}

void decompose_scene_object_matrix4x4(engine::Matrix4x4<float> const& matrix, engine::Vector3<float>& rotation, engine::Vector3<float>& translation,
                                      engine::Vector3<float>& scales) {
    auto const& first_axis = matrix.columns[0];
    auto const& second_axis = matrix.columns[1];
    auto const& third_axis = matrix.columns[2];
    auto const first_length = std::sqrt(first_axis.x * first_axis.x + first_axis.y * first_axis.y + first_axis.z * first_axis.z);
    auto first_scale = 0.0f;
    auto first_second_component = 0.0f;
    if (!(first_length < MINIMUM_AXIS_LENGTH)) {
        auto const inverse = 1.0f / first_length;
        first_second_component = first_axis.y * inverse;
        first_scale = first_length;
    }
    scales.x = first_scale;
    auto const second_length = std::sqrt(second_axis.x * second_axis.x + second_axis.y * second_axis.y + second_axis.z * second_axis.z);
    auto second_first_component = 0.0f;
    auto second_second_component = 0.0f;
    auto second_third_component = 0.0f;
    auto second_scale = 0.0f;
    if (!(second_length < MINIMUM_AXIS_LENGTH)) {
        auto const inverse = 1.0f / second_length;
        second_first_component = second_axis.x * inverse;
        second_second_component = second_axis.y * inverse;
        second_third_component = second_axis.z * inverse;
        second_scale = second_length;
    }
    scales.y = second_scale;
    auto const third_length = std::sqrt(third_axis.x * third_axis.x + third_axis.y * third_axis.y + third_axis.z * third_axis.z);
    if (third_length < MINIMUM_AXIS_LENGTH) {
        scales.z = 0.0f;
        rotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    } else {
        scales.z = third_length;
        if (!(first_scale >= MINIMUM_AXIS_LENGTH) || !(second_scale >= MINIMUM_AXIS_LENGTH) || !(third_length >= MINIMUM_AXIS_LENGTH)) {
            rotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
        } else {
            auto const inverse = 1.0f / third_length;
            auto const third_first_component = third_axis.x * inverse;
            auto const third_third_component = third_axis.z * inverse;
            auto const third_second_component = third_axis.y * inverse;
            auto const negated_second_component = -(third_axis.y * inverse);
            float pitch;
            float yaw;
            float roll;
            if (std::fabs(third_second_component) < 1.0f) {
                pitch = std::asin(negated_second_component);
                if (std::cos(pitch) > 0.0f) {
                    yaw = std::atan2(third_first_component, third_third_component);
                    roll = std::atan2(first_second_component, second_second_component);
                } else {
                    yaw = std::atan2(-third_first_component, -third_third_component);
                    roll = std::atan2(-first_second_component, -second_second_component);
                }
            } else {
                auto const first_square = third_first_component * third_first_component;
                auto const second_square = third_third_component * third_third_component;
                auto const horizontal_length = std::sqrt(first_square + second_square);
                pitch = std::atan2(negated_second_component, horizontal_length);
                if (!(pitch < 0.0f)) {
                    yaw = std::atan2(second_first_component, second_third_component);
                } else {
                    yaw = std::atan2(-second_first_component, -second_third_component);
                }
                roll = 0.0f;
            }
            rotation = {.x = pitch, .y = yaw, .z = roll};
        }
    }
    translation = {.x = matrix.columns[3].x, .y = matrix.columns[3].y, .z = matrix.columns[3].z};
}

}
