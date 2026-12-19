#pragma once

#include "engine/vector.hpp"

namespace engine {
struct Ray {
    Vector3<float> origin;
    Vector3<float> direction;
};
}
