#include "nolimits/view_direction.hpp"

#include <cmath>

namespace nolimits {

namespace {


}

void direction_from_yaw_and_pitch(engine::Vector3<double>* result, double yaw, double pitch) {
    auto const pitch_sine = std::sin(pitch);
    auto const pitch_cosine = std::cos(pitch);
    auto const yaw_sine = std::sin(yaw);
    auto const yaw_cosine = std::cos(yaw);
    *result = engine::normalized(engine::Vector3<double>{.x = yaw_sine * pitch_cosine, .y = pitch_sine, .z = pitch_cosine * -yaw_cosine});
}

}
