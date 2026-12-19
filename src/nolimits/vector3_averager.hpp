#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/g_force_accumulator.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace nolimits {
struct Vector3Averager {
    double inverse_count = 0;
    std::array<engine::Vector3<float>, 10> samples = {};
    std::int32_t index = 0;
    std::int32_t count = 0;

    engine::Vector3<float> average() const;
};
}
