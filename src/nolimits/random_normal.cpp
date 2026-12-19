#include "nolimits/random_normal.hpp"

#include "engine/pseudo_number_generator.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nolimits {

namespace {

constexpr std::int32_t MAXIMUM_ATTEMPTS = 1000;

}

double random_normal(double mean, double deviation) {
    auto remaining_attempts = MAXIMUM_ATTEMPTS;
    double first;
    double squared_radius;
    while (true) {
        first = std::clamp(engine::random_fraction() * 2.0 + -1.0, -1.0, 1.0);
        auto const second_fraction = engine::random_fraction();
        --remaining_attempts;
        if (remaining_attempts == 0) {
            return first * deviation + mean;
        }
        auto const second = std::clamp(second_fraction * 2.0 + -1.0, -1.0, 1.0);
        auto const squared_second = second * second;
        squared_radius = first * first + squared_second;
        auto const below_upper_limit = !(squared_radius >= 1.0);
        if (below_upper_limit && !(squared_radius < 0.001)) {
            break;
        }
    }
    auto const factor = std::sqrt(std::log(squared_radius) * -2.0 / squared_radius);
    first = first * factor;
    return first * deviation + mean;
}

}
