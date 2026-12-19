#include "nolimits/structure_frame.hpp"

#include "engine/angle.hpp"
#include "nolimits/track.hpp"

#include <cmath>

namespace nolimits {

void remove_frame_roll(engine::Matrix4x3rm<float>& frame) {
    auto const right_z = frame.rows[0][2];
    auto const up_z = frame.rows[1][2];
    auto const forward_z = frame.rows[2][2];
    auto yaw = std::atan2(right_z, forward_z);
    auto const spin = std::atan2(-frame.rows[0][1], -frame.rows[2][1]) - yaw;
    auto const wrapped = static_cast<float>(engine::wrap_radians(spin, true));
    auto const scaled = (std::fabs(up_z) + -0.9f) / 0.100000024f;
    auto const blend = scaled > 0 ? (scaled > 1.0f ? 1.0f : scaled) : scaled;
    auto const blended = blend * wrapped + yaw;
    yaw = !(std::fabs(up_z) >= 0.9f) ? yaw : blended;
    auto const pitch = std::atan2(-up_z, std::sqrt(right_z * right_z + forward_z * forward_z));
    auto const translation_x = frame.rows[0][3];
    auto const translation_y = frame.rows[1][3];
    auto const translation_z = frame.rows[2][3];
    frame.set_rotation_around_y(yaw);
    frame.rotate_locally_around_x(pitch);
    frame.rows[0][3] = translation_x;
    frame.rows[1][3] = translation_y;
    frame.rows[2][3] = translation_z;
}

}
