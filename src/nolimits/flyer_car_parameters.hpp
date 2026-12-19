#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct FlyerCarParameters {
    std::array<double, 2> origin;
    double tilt_angle_degrees;
    std::array<std::array<double, 3>, 8> pivot_offsets;
    double tilting_duration;
    double untilting_duration;
    double tilting_rate;
    double untilting_rate;
    std::array<std::uint8_t, 5> presence_flags;

    template <typename Car>
    void copy_to(Car& car) const;

private:
    static engine::Vector3<float> to_single_precision(std::array<double, 3> const& offsets);
};

}
