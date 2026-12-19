#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <vector>

namespace engine::lightwave {
struct Key_LWS3 {
    double value = 0;
    double time = 0;
    std::array<double, 6> shape_parameters = {};
    std::uint8_t shape = 0;

    double between(Key_LWS3 const& next, double next_time, double at_time) const;
};
}
