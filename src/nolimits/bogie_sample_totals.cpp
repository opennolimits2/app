#include "nolimits/bogie_sample_totals.hpp"

namespace nolimits {
void BogieSampleTotals::normalize() {
    if (first_group_weight == 0) {
        first_group_normalized = false;
    } else {
        first_group_curve = {.x = first_group_curve.x / first_group_weight, .y = first_group_curve.y / first_group_weight};
        first_group_sum = first_group_sum / first_group_weight;
        first_group_normalized = true;
    }
    if (second_group_weight == 0) {
        second_group_normalized = false;
    } else {
        second_group_curve = {.x = second_group_curve.x / second_group_weight, .y = second_group_curve.y / second_group_weight};
        second_group_sum = second_group_sum / second_group_weight;
        second_group_normalized = true;
    }
    if (sample_count == 0) {
        length_sum = 0;
        return;
    }
    length_sum = length_sum / static_cast<double>(sample_count);
}
}
