#include "engine/eigen_decomposition.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
constexpr std::int32_t MAXIMUM_ITERATIONS = 32;

void rotate_columns(std::int32_t size, EigenMatrix& matrix, std::int32_t column, float sine, float cosine) {
    for (std::int32_t row = 0; row < size; ++row) {
        auto& values = matrix[row];
        auto const value = values[column + 1];
        values[column + 1] = sine * values[column] + cosine * value;
        values[column] = cosine * values[column] - sine * value;
    }
}
}

bool EigenDecomposition::tridiagonal_ql() {
    for (std::int32_t first = 0; first < size; ++first) {
        std::int32_t iteration = 0;
        for (; iteration < MAXIMUM_ITERATIONS; ++iteration) {
            auto last = first;
            for (; last <= size - 2; ++last) {
                auto const sum = std::fabs(diagonal[last]) + std::fabs(diagonal[last + 1]);
                if (std::fabs(subdiagonal[last]) + sum == sum) {
                    break;
                }
            }
            if (last == first) {
                break;
            }
            float shift = (diagonal[first + 1] - diagonal[first]) / (2.0 * subdiagonal[first]);
            float radius = std::sqrt(shift * shift + 1.0);
            if (shift < 0) {
                shift = diagonal[last] - diagonal[first] + subdiagonal[first] / (shift - radius);
            } else {
                shift = diagonal[last] - diagonal[first] + subdiagonal[first] / (shift + radius);
            }
            float sine = 1;
            float cosine = 1;
            float correction = 0;
            for (auto column = last - 1; column >= first; --column) {
                auto const scaled_sine = sine * subdiagonal[column];
                auto const scaled_cosine = cosine * subdiagonal[column];
                if (std::fabs(scaled_sine) >= std::fabs(shift)) {
                    cosine = shift / scaled_sine;
                    radius = std::sqrt(cosine * cosine + 1.0);
                    subdiagonal[column + 1] = scaled_sine * radius;
                    sine = 1.0f / radius;
                    cosine *= sine;
                } else {
                    sine = scaled_sine / shift;
                    radius = std::sqrt(sine * sine + 1.0);
                    subdiagonal[column + 1] = shift * radius;
                    cosine = 1.0f / radius;
                    sine *= cosine;
                }
                shift = diagonal[column + 1] - correction;
                radius = (diagonal[column] - shift) * sine + 2.0 * scaled_cosine * cosine;
                correction = sine * radius;
                diagonal[column + 1] = shift + correction;
                shift = cosine * radius - scaled_cosine;
                rotate_columns(size, matrix, column, sine, cosine);
            }
            diagonal[first] -= correction;
            subdiagonal[first] = shift;
            subdiagonal[last] = 0;
        }
        if (iteration == MAXIMUM_ITERATIONS) {
            return false;
        }
    }
    return true;
}

void EigenDecomposition::decompose_symmetric3() {
    auto& first_row = matrix[0];
    auto& second_row = matrix[1];
    auto& third_row = matrix[2];
    auto const m00 = first_row[0];
    auto m01 = first_row[1];
    auto m02 = first_row[2];
    auto const m11 = second_row[1];
    auto const m12 = second_row[2];
    auto const m22 = third_row[2];
    diagonal[0] = m00;
    subdiagonal[2] = 0;
    if (m02 != 0) {
        auto const length = std::sqrt(m01 * m01 + m02 * m02);
        auto const inverse_length = 1.0f / length;
        m01 *= inverse_length;
        m02 *= inverse_length;
        float const reflection = 2.0 * m01 * m12 + m02 * (m22 - m11);
        diagonal[1] = m11 + m02 * reflection;
        diagonal[2] = m22 - m02 * reflection;
        subdiagonal[0] = length;
        subdiagonal[1] = m12 - m01 * reflection;
        first_row[0] = 1;
        first_row[1] = 0;
        first_row[2] = 0;
        second_row[0] = 0;
        second_row[1] = m01;
        second_row[2] = m02;
        third_row[0] = 0;
        third_row[1] = m02;
        third_row[2] = -m01;
    } else {
        diagonal[1] = m11;
        diagonal[2] = m22;
        subdiagonal[0] = m01;
        subdiagonal[1] = m12;
        first_row[0] = 1;
        first_row[1] = 0;
        first_row[2] = 0;
        second_row[0] = 0;
        second_row[1] = 1;
        second_row[2] = 0;
        third_row[0] = 0;
        third_row[1] = 0;
        third_row[2] = 1;
    }
    tridiagonal_ql();
    for (std::int32_t first = 0; first <= size - 2; ++first) {
        auto minimum_index = first;
        auto minimum = diagonal[first];
        for (auto index = first + 1; index < size; ++index) {
            if (diagonal[index] < minimum) {
                minimum_index = index;
                minimum = diagonal[index];
            }
        }
        if (minimum_index == first) {
            continue;
        }
        diagonal[minimum_index] = diagonal[first];
        diagonal[first] = minimum;
        for (std::int32_t row = 0; row < size; ++row) {
            auto& values = matrix[row];
            auto const value = values[first];
            values[first] = values[minimum_index];
            values[minimum_index] = value;
        }
    }
}
}
