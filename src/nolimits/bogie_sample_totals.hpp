#pragma once

#include "engine/vector.hpp"
#include "nolimits/track_position.hpp"

#include <cstdint>

namespace nolimits {
struct BogieSampleTotals {
    double height_energy = 0;
    double friction_energy = 0;
    double length_sum = 0;
    double peak_value = 0;
    std::int32_t sample_count = 0;
    bool has_peak = false;
    bool ignores_height_energy = false;
    double first_group_sum = 0;
    double first_group_weight = 0;
    engine::Vector2<double> first_group_curve{};
    bool first_group_normalized = false;
    double second_group_sum = 0;
    double second_group_weight = 0;
    engine::Vector2<double> second_group_curve{};
    bool second_group_normalized = false;

    void normalize();
};
}
