#include "nolimits/supports.hpp"

#include "engine/angle.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <cmath>

namespace nolimits {

void beam_frame(engine::Vector3<float> const& start, engine::Vector3<float> const& end, bool absolute_roll, engine::Matrix4x3rm<float>& frame,
                engine::Vector3<float>& local_end, float roll) {
    auto const delta_x = end.x - start.x;
    auto const delta_y = end.y - start.y;
    auto const delta_z = end.z - start.z;
    auto const horizontal_length = std::sqrt(delta_x * delta_x + delta_z * delta_z);
    auto const pitch = std::atan2(delta_y, horizontal_length);
    auto const yaw = std::atan2(-delta_x, -delta_z);
    frame.set_rotation_around_y(yaw);
    frame.rotate_locally_around_x(pitch);
    if (absolute_roll) {
        auto const heading = std::atan2(frame.rows[0][1], -frame.rows[2][1]);
        auto angle = static_cast<float>(engine::wrap_radians(static_cast<double>(roll - heading), true));
        if (angle != 0) {
            auto const negated = -angle;
            angle = !(delta_y >= 0) ? negated : angle;
            frame.rotate_locally_around_z(angle);
        }
    } else if (roll != 0) {
        frame.rotate_locally_around_z(-roll);
    }
    frame.rows[0][3] = start.x;
    frame.rows[1][3] = start.y;
    frame.rows[2][3] = start.z;
    local_end = end;
}

}
