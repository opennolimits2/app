#include "engine/spline.hpp"

#include "engine/aligned_memory.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::Spline {

bool build_interpolating_spline(std::size_t interval_count, double const* knots, double const* values, std::int32_t start_condition,
                                std::int32_t end_condition, CubicPolynomial* polynomials, double start_value, double end_value) {
    if (interval_count == 0) {
        return false;
    }
    for (std::size_t index = 0; index < interval_count; ++index) {
        if (knots[index + 1] <= knots[index]) {
            return false;
        }
    }
    auto const last = interval_count;
    auto const row_count = interval_count + 1;
    std::vector<double> scratch(5 * row_count);
    auto* band = scratch.data();
    auto* right_side = band + 3 * row_count;
    auto* solution = right_side + row_count;
    auto band_at = [&](std::size_t row, std::size_t column) -> double& {
        return band[row + 2 * column + 1];
    };
    if (start_condition == 1) {
        right_side[0] = (values[1] - values[0]) / (knots[1] - knots[0]) - start_value;
        band_at(0, 0) = (knots[1] - knots[0]) / 3;
        band_at(0, 1) = (knots[1] - knots[0]) / 6;
    } else if (start_condition == 0) {
        right_side[0] = 0;
        band_at(0, 0) = 1;
        band_at(0, 1) = -1;
    } else {
        right_side[0] = start_value;
        band_at(0, 0) = 1;
        band_at(0, 1) = 0;
    }
    for (std::size_t row = 1; row < last; ++row) {
        right_side[row] = (values[row + 1] - values[row]) / (knots[row + 1] - knots[row]) - (values[row] - values[row - 1]) / (knots[row] - knots[row - 1]);
        band_at(row, row - 1) = (knots[row] - knots[row - 1]) / 6;
        band_at(row, row) = (knots[row + 1] - knots[row - 1]) / 3;
        band_at(row, row + 1) = (knots[row + 1] - knots[row]) / 6;
    }
    if (end_condition == 1) {
        right_side[last] = end_value - (values[last] - values[last - 1]) / (knots[last] - knots[last - 1]);
        band_at(last, last - 1) = (knots[last] - knots[last - 1]) / 6;
        band_at(last, last) = (knots[last] - knots[last - 1]) / 3;
    } else if (end_condition == 0) {
        right_side[last] = 0;
        band_at(last, last - 1) = -1;
        band_at(last, last) = 1;
    } else {
        right_side[last] = end_value;
        band_at(last, last - 1) = 0;
        band_at(last, last) = 1;
    }
    if (last == 1 && start_condition == 0) {
        solution[0] = 0;
        solution[1] = 0;
    } else {
        for (std::size_t row = 0; row < row_count; ++row) {
            solution[row] = right_side[row];
        }
        for (std::size_t row = 0; row < last; ++row) {
            auto const factor = -band_at(row + 1, row) / band_at(row, row);
            band_at(row + 1, row + 1) = factor * band_at(row, row + 1) + band_at(row + 1, row + 1);
            solution[row + 1] = factor * solution[row] + solution[row + 1];
        }
        solution[last] = solution[last] / band_at(last, last);
        for (auto row = last; row-- > 0;) {
            solution[row] = (solution[row] - band_at(row, row + 1) * solution[row + 1]) / band_at(row, row);
        }
    }
    auto const polynomial_count = last > 1 ? last : 1;
    for (std::size_t index = 0; index < polynomial_count; ++index) {
        auto const spacing = knots[index + 1] - knots[index];
        auto& polynomial = polynomials[index];
        polynomial.cubic = (solution[index + 1] - solution[index]) / (spacing * 6);
        polynomial.quadratic = solution[index] * 0.5;
        auto const slope = (values[index + 1] - values[index]) / spacing;
        polynomial.linear = spacing / -6.0 * (solution[index] * 2 + solution[index + 1]) + slope;
        polynomial.constant = values[index];
    }
    return true;
}

std::int32_t build_interpolating_spline_control_points(std::int32_t dimension, std::int32_t interval_count, double const* knots,
                                                       void const* points, std::int32_t stride, std::int32_t start_condition,
                                                       double const* start_tangent, std::int32_t end_condition, double const* end_tangent,
                                                       double* control_points) {
    if (interval_count < 1) {
        return 0;
    }
    auto const count = static_cast<std::size_t>(interval_count);
    for (std::size_t index = 1; index != count + 1; ++index) {
        if (knots[index] <= knots[index - 1]) {
            return 0;
        }
    }
    auto const rows = static_cast<std::uint32_t>(interval_count) + 1;
    auto const total = static_cast<std::int32_t>(rows * 5 + (rows + (static_cast<std::uint32_t>(interval_count) + 3) * 2));
    auto const byte_count = static_cast<std::size_t>(total) * sizeof(double);
    auto* const buffer = total == 0 ? nullptr : static_cast<double*>(allocate_aligned_memory(byte_count));
    auto* const lower = buffer;
    auto* const diagonal = buffer + (count + 1);
    auto* const upper = buffer + 2 * (count + 1);
    auto* const pivots = buffer + 3 * (count + 1);
    auto* const multipliers = buffer + (4 * count + 5);
    auto* const right_side = buffer + (5 * count + 5);
    auto* const solution = buffer + (6 * count + 8);
    auto* const forward = buffer + (7 * count + 11);
    if (interval_count == 1) {
        lower[0] = 0;
        lower[1] = 0;
        diagonal[0] = 1;
        diagonal[1] = 1;
        upper[0] = 0;
        upper[1] = 0;
    } else if (interval_count == 2) {
        diagonal[0] = 1;
        auto const first = knots[1] - knots[0];
        auto const second = knots[2] - knots[1];
        auto const sum = first + second;
        lower[1] = second * second / sum;
        auto const cross = first * second / sum;
        diagonal[1] = cross + cross;
        upper[1] = first * first / sum;
        lower[1] = lower[1] / sum;
        diagonal[1] = diagonal[1] / sum;
        upper[1] = upper[1] / sum;
        diagonal[2] = 1;
        lower[2] = 0;
        upper[2] = 0;
    } else {
        auto const first = knots[1] - knots[0];
        auto const second = knots[2] - knots[1];
        auto const third = knots[3] - knots[2];
        auto const sum = first + second;
        diagonal[0] = 1;
        upper[0] = 0;
        lower[1] = second * second / sum;
        auto const head = first * second / sum;
        auto const wide = sum + third;
        diagonal[1] = head + first * (second + third) / wide;
        upper[1] = first * first / wide;
        lower[1] = lower[1] / sum;
        diagonal[1] = diagonal[1] / sum;
        upper[1] = upper[1] / sum;
        if (interval_count >= 4) {
            for (std::size_t index = 2; index != count - 1; ++index) {
                auto const gap_before = knots[index - 1] - knots[index - 2];
                auto const gap_near = knots[index] - knots[index - 1];
                auto const gap_far = knots[index + 1] - knots[index];
                auto const gap_beyond = knots[index + 2] - knots[index + 1];
                auto const middle = gap_near + gap_far;
                auto const wide_start = gap_before + middle;
                lower[index] = gap_far * gap_far / wide_start;
                auto const start_part = gap_far * (gap_before + gap_near) / wide_start;
                auto const wide_end = middle + gap_beyond;
                auto const end_part = gap_near * (gap_far + gap_beyond) / wide_end;
                diagonal[index] = start_part + end_part;
                upper[index] = gap_near * gap_near / wide_end;
                lower[index] = lower[index] / middle;
                diagonal[index] = diagonal[index] / middle;
                upper[index] = upper[index] / middle;
            }
        }
        auto const gap_before = knots[count - 2] - knots[count - 3];
        auto const gap_near = knots[count - 1] - knots[count - 2];
        auto const gap_far = knots[count] - knots[count - 1];
        auto const middle = gap_near + gap_far;
        auto const wide_start = gap_before + middle;
        lower[count - 1] = gap_far * gap_far / wide_start;
        auto const start_part = gap_far * (gap_before + gap_near) / wide_start;
        auto const end_part = gap_near * gap_far / middle;
        diagonal[count - 1] = end_part + start_part;
        upper[count - 1] = gap_near * gap_near / middle;
        lower[count - 1] = lower[count - 1] / middle;
        diagonal[count - 1] = diagonal[count - 1] / middle;
        upper[count - 1] = upper[count - 1] / middle;
        lower[count] = 0;
        diagonal[count] = 1;
        upper[count] = 0;
    }
    pivots[0] = diagonal[0];
    auto pivot = diagonal[0];
    for (std::size_t index = 0; index != count; ++index) {
        multipliers[index] = lower[index + 1] / pivot;
        pivot = diagonal[index + 1] - multipliers[index] * upper[index];
        pivots[index + 1] = pivot;
    }
    if (dimension < 1) {
        if (buffer != nullptr) {
            free_aligned_memory(buffer);
        }
        return 1;
    }
    auto const dimension_count = static_cast<std::size_t>(static_cast<std::uint32_t>(dimension));
    auto const byte_stride = static_cast<std::int64_t>(stride);
    for (std::size_t component = 0; component != dimension_count; ++component) {
        auto const* const source = static_cast<std::byte const*>(points) + component * sizeof(double);
        for (std::size_t index = 0; index != count + 1; ++index) {
            right_side[index + 1] = *reinterpret_cast<double const*>(source + byte_stride * static_cast<std::int64_t>(index));
        }
        right_side[0] = right_side[1];
        right_side[count + 2] = right_side[count + 1];
        if (start_condition == 0) {
            right_side[1] = (knots[1] - knots[0]) / 3.0 * start_tangent[component] + right_side[0];
        } else if (interval_count == 1) {
            right_side[1] = (right_side[0] * 2.0 + right_side[3]) / 3.0;
        } else {
            auto const share = (knots[2] - knots[1]) / (knots[2] - knots[0]);
            auto const remainder = 1.0 - share;
            auto const negative_share_square = share * -share;
            auto numerator = negative_share_square * right_side[0] + right_side[2];
            auto const negative_remainder_square = remainder * -remainder;
            auto const last_value = interval_count == 2 ? right_side[4] : right_side[3];
            numerator = negative_remainder_square * last_value + numerator;
            numerator = numerator / ((share + share) * remainder);
            auto const blend = remainder * numerator;
            auto sum = share * right_side[0] + blend;
            sum = sum + sum;
            sum = sum / 3.0;
            right_side[1] = right_side[0] / 3.0 + sum;
        }
        if (end_condition == 0) {
            right_side[count + 1] = (knots[count] - knots[count - 1]) / -3.0 * end_tangent[component] + right_side[count + 2];
        } else if (interval_count == 2) {
            auto const share = (knots[2] - knots[1]) / (knots[2] - knots[0]);
            auto const remainder = 1.0 - share;
            auto const negative_share_square = share * -share;
            auto value = negative_share_square * right_side[0] + right_side[2];
            auto const negative_remainder_square = remainder * -remainder;
            value = negative_remainder_square * right_side[4] + value;
            value = value / ((share + share) * remainder);
            auto const blend = remainder * right_side[4];
            value = share * value + blend;
            value = value + value;
            value = value / 3.0;
            right_side[3] = right_side[4] / 3.0 + value;
        } else if (interval_count == 1) {
            right_side[2] = (right_side[3] * 2.0 + right_side[0]) / 3.0;
        } else {
            auto const share = (knots[count] - knots[count - 1]) / (knots[count] - knots[count - 2]);
            auto const remainder = 1.0 - share;
            auto const negative_share_square = share * -share;
            auto value = negative_share_square * right_side[count - 1] + right_side[count];
            auto const negative_remainder_square = remainder * -remainder;
            value = negative_remainder_square * right_side[count + 2] + value;
            value = value / ((share + share) * remainder);
            auto const blend = remainder * right_side[count + 2];
            value = share * value + blend;
            value = value + value;
            value = value / 3.0;
            right_side[count + 1] = right_side[count + 2] / 3.0 + value;
        }
        solution[0] = right_side[0];
        solution[1] = right_side[1];
        forward[0] = right_side[1];
        auto carried = right_side[1];
        for (std::size_t index = 0; index != count; ++index) {
            carried = right_side[index + 2] - multipliers[index] * carried;
            forward[index + 1] = carried;
        }
        solution[count + 1] = forward[count] / pivots[count];
        if (interval_count >= 2) {
            for (auto index = count - 1; index >= 1; --index) {
                solution[index + 1] = (forward[index] - upper[index] * solution[index + 2]) / pivots[index];
            }
        }
        solution[count + 2] = right_side[count + 2];
        for (std::size_t index = 0; index != count + 3; ++index) {
            control_points[dimension_count * index + component] = solution[index];
        }
    }
    if (buffer != nullptr) {
        free_aligned_memory(buffer);
    }
    return 1;
}

}
