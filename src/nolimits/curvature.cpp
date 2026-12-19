#include "nolimits/curvature.hpp"

#include "engine/matrix.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/units.hpp"

#include <cmath>

namespace nolimits {
engine::Vector2<double> curvature_between(engine::Matrix4x3rm<double> const& from, engine::Matrix4x3rm<double> const& to, double distance) {
    auto offset = engine::Vector3<double>{
        .x = to.rows[0][3] - from.rows[0][3],
        .y = to.rows[1][3] - from.rows[1][3],
        .z = to.rows[2][3] - from.rows[2][3],
    };
    auto inverse_rotation = engine::Matrix4x3rm<double>{
        .rows = {{
            {from.rows[0][0], from.rows[1][0], from.rows[2][0], 0},
            {from.rows[0][1], from.rows[1][1], from.rows[2][1], 0},
            {from.rows[0][2], from.rows[1][2], from.rows[2][2], 0},
        }},
    };
    auto local = inverse_rotation.rotate_vector(offset);
    auto inverse_distance = 1 / distance;
    auto lateral = std::atan2(local.x, -local.z);
    auto vertical = std::atan2(local.y, -local.z);
    return {.x = inverse_distance * (lateral + lateral), .y = inverse_distance * (vertical + vertical)};
}

engine::Vector2<double> curvature_acceleration(engine::Vector2<double> const& curvature, engine::Matrix4x3rm<double> const& frame, double speed) {
    auto const squared_speed = speed * speed;
    return {.x = frame.rows[1][0] + units::g_force(curvature.x * squared_speed), .y = frame.rows[1][1] + units::g_force(curvature.y * squared_speed)};
}
}
