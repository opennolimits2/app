#pragma once

#include "engine/vector.hpp"

#include <cstdint>

namespace nolimits {

struct BoltInstance {
    engine::Vector3<float> position;
    engine::Vector3<float> direction;
    float size = 0;
    bool nut = false;
};

}
