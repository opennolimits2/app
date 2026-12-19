#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"

namespace nolimits {

struct SoundListener {
    engine::Matrix4x3rm<float> orientation;
    engine::Matrix4x3rm<float> inverse_orientation;
    engine::Vector3<float> position;
    engine::Vector3<float> velocity;
};

}
