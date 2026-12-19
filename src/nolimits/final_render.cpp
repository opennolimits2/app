#include "nolimits/final_render.hpp"

#include "engine/scalar_math.hpp"
#include "nolimits/coaster.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {

void align_level_of_detail_counts(std::int32_t* first_count, std::int32_t* second_count, std::int32_t* third_count, std::int32_t* fourth_count,
                                  std::int32_t* first_steps, std::int32_t* second_steps, std::int32_t* third_steps, std::int32_t* fourth_steps,
                                  double length, double spacing) {
    auto const ceiling_steps = [](std::int32_t value, std::int32_t base, std::int32_t step) {
        auto const below = base < value;
        auto const upper = value > base ? value : base;
        auto const lower = base + (below ? 1 : 0);
        auto const quotient = static_cast<std::uint32_t>(upper - lower) / static_cast<std::uint32_t>(step);
        return static_cast<std::int32_t>(quotient) + (below ? 1 : 0);
    };
    auto const requested_fourth_count = *fourth_count;
    auto const requested_third_count = *third_count;
    auto const ratio = length / spacing;
    auto const nearest = static_cast<std::int32_t>(ratio + (!(ratio >= 0.0) ? -0x1.ffffffffffffcp-2 : 0.5));
    auto const step = nearest > 1 ? nearest : 1;
    auto const fourth_minimum = nearest > requested_fourth_count ? nearest : requested_fourth_count;
    auto const fourth_clamped = fourth_minimum > 1 ? fourth_minimum : 1;
    auto multiple =
        static_cast<std::int32_t>(static_cast<std::uint32_t>(fourth_clamped - 1) / static_cast<std::uint32_t>(step)) + 1;
    auto const aligned_fourth = step * multiple;
    multiple += ceiling_steps(requested_third_count, aligned_fourth, step);
    auto const aligned_third = step * multiple;
    multiple += ceiling_steps(*second_count, aligned_third, step);
    auto const aligned_second = step * multiple;
    multiple += ceiling_steps(*first_count, aligned_second, step);
    auto const aligned_first = step * multiple;
    *fourth_steps = static_cast<std::int32_t>(static_cast<std::uint32_t>(aligned_fourth) / static_cast<std::uint32_t>(step));
    *third_steps = static_cast<std::int32_t>(static_cast<std::uint32_t>(aligned_third) / static_cast<std::uint32_t>(step));
    *second_steps = static_cast<std::int32_t>(static_cast<std::uint32_t>(aligned_second) / static_cast<std::uint32_t>(step));
    *first_steps = static_cast<std::int32_t>(static_cast<std::uint32_t>(aligned_first) / static_cast<std::uint32_t>(step));
    *first_count = aligned_first;
    *second_count = aligned_second;
    *third_count = aligned_third;
    *fourth_count = aligned_fourth;
}

namespace {
constexpr std::array<double, 24> STANDARD_TUBE_SIZES = {
    0.15, 0.165, 0.175, 0.185, 0x1.9999999999999p-3, 0.21,
    0.22, 0.25, 0.285, 0.315, 0.34, 0.395,
    0.445, 0.505, 0.565, 0.615, 0.67, 0.78,
    0.895, 1.015, 1.115, 1.23, 1.34, 1.455,
};

constexpr std::array<double, 24> STANDARD_TUBE_DIAMETERS = {
    0.018, 0.02, 0.02, 0.02, 0.022, 0.022,
    0.022, 0.024, 0.024, 0.026, 0.026, 0.028,
    0.028, 0.03, 0.032, 0.032, 0.034, 0.036,
    0.04, 0.044, 0.046, 0.05, 0.052, 0.056,
};

constexpr auto LARGEST_WALL_THICKNESS = 0.0015;
}

void standard_tube_dimensions(float diameter, double& standard_diameter, double& wall_thickness) {
    auto const tube_size_distance = [diameter](std::size_t index) {
        return std::fabs(static_cast<float>(STANDARD_TUBE_SIZES[index] - static_cast<double>(diameter)));
    };
    auto closest = tube_size_distance(0);
    std::size_t closest_index = 0;
    for (std::size_t index = 1; index < STANDARD_TUBE_SIZES.size(); ++index) {
        auto const distance = tube_size_distance(index);
        if (distance < closest) {
            closest = distance;
            closest_index = index;
        }
    }
    auto const selected = STANDARD_TUBE_DIAMETERS[closest_index];
    standard_diameter = selected;
    auto const thickness = selected / 20.0;
    wall_thickness = thickness < LARGEST_WALL_THICKNESS ? thickness : LARGEST_WALL_THICKNESS;
}
}
