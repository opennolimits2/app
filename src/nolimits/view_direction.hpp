#pragma once

#include "engine/vector.hpp"

namespace nolimits {

void direction_from_yaw_and_pitch(engine::Vector3<double>* result, double yaw, double pitch);

}
