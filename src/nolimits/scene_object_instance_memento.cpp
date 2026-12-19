#include "engine/allege.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"

#include <cmath>

namespace nolimits {
namespace {
constexpr double AXIS_EPSILON = 0x1p-22;

}

void report_wrong_memento_class() {
    engine::Tools::intern_error("Wrong memento class");
}

void decompose_transform_frame(engine::Matrix4x3rm<double> const* frame, engine::Vector3<double>* rotation, engine::Vector3<double>* translation,
                               engine::Vector3<double>* scale) {
    auto const& rows = frame->rows;
    auto const x_axis_x = rows[0][0];
    auto const x_axis_y = rows[1][0];
    auto const x_axis_z = rows[2][0];
    auto const y_axis_x = rows[0][1];
    auto const y_axis_y = rows[1][1];
    auto const y_axis_z = rows[2][1];
    auto const x_axis_y_squared = x_axis_y * x_axis_y;
    auto const x_length = std::sqrt(x_axis_z * x_axis_z + (x_axis_x * x_axis_x + x_axis_y_squared));
    double x_normal_y = 0.0;
    double x_scale = 0.0;
    if (!(x_length < engine::negligible_magnitude<double>)) {
        auto const inverse = 1.0 / x_length;
        x_normal_y = x_axis_y * inverse;
        x_scale = x_length;
    }
    auto const z_axis_x = rows[0][2];
    auto const z_axis_y = rows[1][2];
    auto const z_axis_z = rows[2][2];
    scale->x = x_scale;
    auto const y_axis_y_squared = y_axis_y * y_axis_y;
    auto const y_length = std::sqrt(y_axis_z * y_axis_z + (y_axis_x * y_axis_x + y_axis_y_squared));
    double y_normal_x = 0.0;
    double y_normal_y = 0.0;
    double y_normal_z = 0.0;
    double y_scale = 0.0;
    if (!(y_length < engine::negligible_magnitude<double>)) {
        auto const inverse = 1.0 / y_length;
        y_normal_x = y_axis_x * inverse;
        y_normal_y = y_axis_y * inverse;
        y_normal_z = y_axis_z * inverse;
        y_scale = y_length;
    }
    scale->y = y_scale;
    auto const z_axis_y_squared = z_axis_y * z_axis_y;
    auto const z_length = std::sqrt(z_axis_z * z_axis_z + (z_axis_x * z_axis_x + z_axis_y_squared));
    auto const set_zero_rotation = [rotation] {
        rotation->x = 0.0;
        rotation->y = 0.0;
        rotation->z = 0.0;
    };
    if (z_length < engine::negligible_magnitude<double>) {
        scale->z = 0.0;
        set_zero_rotation();
    } else {
        scale->z = z_length;
        if (!(x_scale >= AXIS_EPSILON) || !(y_scale >= AXIS_EPSILON) || !(z_length >= AXIS_EPSILON)) {
            set_zero_rotation();
        } else {
            auto const inverse = 1.0 / z_length;
            auto const z_normal_x = z_axis_x * inverse;
            auto const z_normal_z = z_axis_z * inverse;
            auto const z_normal_y = z_axis_y * inverse;
            auto const negative_z_normal_y = -(z_axis_y * inverse);
            double pitch;
            double yaw;
            double roll;
            if (!(std::fabs(z_normal_y) < 1.0)) {
                auto const squared_x = z_normal_x * z_normal_x;
                auto const squared_z = z_normal_z * z_normal_z;
                auto const horizontal = std::sqrt(squared_x + squared_z);
                pitch = std::atan2(negative_z_normal_y, horizontal);
                if (!(pitch < 0.0)) {
                    yaw = std::atan2(y_normal_x, y_normal_z);
                } else {
                    yaw = std::atan2(-y_normal_x, -y_normal_z);
                }
                roll = 0.0;
            } else {
                pitch = std::asin(negative_z_normal_y);
                if (std::cos(pitch) > 0.0) {
                    yaw = std::atan2(z_normal_x, z_normal_z);
                    roll = std::atan2(x_normal_y, y_normal_y);
                } else {
                    yaw = std::atan2(-z_normal_x, -z_normal_z);
                    roll = std::atan2(-x_normal_y, -y_normal_y);
                }
            }
            rotation->x = pitch;
            rotation->y = yaw;
            rotation->z = roll;
        }
    }
    translation->x = rows[0][3];
    translation->y = rows[1][3];
    translation->z = rows[2][3];
}
}
