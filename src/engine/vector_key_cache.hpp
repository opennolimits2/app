#pragma once

#include "engine/flags.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
struct VectorKeyCache {
    double time = 0;
    double inverse_duration = 0;
    Vector3<float> value;
    Vector3<float> tangent_at_from;
    Vector3<float> tangent_at_to;

    bool interpolates(std::int32_t index, std::size_t count, double at_time) const;
};
}
