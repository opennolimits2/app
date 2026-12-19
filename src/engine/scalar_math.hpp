#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <numbers>

namespace engine {

template <typename Real>
constexpr Real negligible_magnitude = std::numeric_limits<Real>::epsilon() * 2;

inline float unit_clamped(float value) {
    return value > 0 ? std::fmin(value, 1.0f) : 0.0f;
}

inline double unit_clamped(double value) {
    return value > 0 ? std::fmin(value, 1.0) : 0.0;
}

inline float normalized_byte(std::uint8_t value) {
    return static_cast<float>(value) / 255.0f;
}

inline float clamped(float value, float lower, float upper) {
    return value > lower ? std::fmin(value, upper) : lower;
}

inline std::int32_t round_to_integer(float value) {
    auto const rounding = value < 0.0f ? -0.49999988f : 0.5f;
    return static_cast<std::int32_t>(value + rounding);
}

inline std::int32_t round_to_integer(double value) {
    auto const rounding = value < 0.0 ? -0x1.ffffffffffffcp-2 : 0.5;
    return static_cast<std::int32_t>(value + rounding);
}

inline std::int32_t scaled_rounded(std::int32_t value, float factor) {
    return round_to_integer(factor * static_cast<float>(value));
}

inline double clamped(double value, double lower, double upper) {
    return value > lower ? std::fmin(value, upper) : lower;
}

inline std::int32_t clamped(std::int32_t value, std::int32_t lower, std::int32_t upper) {
    auto const limited = value < upper ? value : upper;
    return limited > lower ? limited : lower;
}

inline std::int32_t truncated_to_int32(float value) {
    if (std::isnan(value)) {
        return 0;
    }
    if (value >= 2147483648.0f) {
        return std::numeric_limits<std::int32_t>::max();
    }
    if (value <= -2147483648.0f) {
        return std::numeric_limits<std::int32_t>::min();
    }
    return static_cast<std::int32_t>(value);
}

inline std::int64_t truncated_to_int64(double value) {
    if (std::isnan(value)) {
        return 0;
    }
    if (value >= 9223372036854775808.0) {
        return std::numeric_limits<std::int64_t>::max();
    }
    if (value <= -9223372036854775808.0) {
        return std::numeric_limits<std::int64_t>::min();
    }
    return static_cast<std::int64_t>(value);
}

inline std::int32_t wrapped_sum(std::int32_t left, std::int32_t right) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(left) + static_cast<std::uint32_t>(right));
}

inline std::int32_t wrapped_difference(std::int32_t first, std::int32_t second) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(first) - static_cast<std::uint32_t>(second));
}

inline std::int32_t wrapped_product(std::int32_t left, std::int32_t right) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(left) * static_cast<std::uint32_t>(right));
}

inline std::int32_t wrapped_absolute(std::int32_t value) {
    if (value < 0) {
        return static_cast<std::int32_t>(0u - static_cast<std::uint32_t>(value));
    }
    return value;
}

inline std::int32_t half_toward_zero(std::int32_t value) {
    return value / 2;
}

inline std::uint16_t load_unsigned_16(std::uint8_t const* address) {
    std::uint16_t value;
    std::memcpy(&value, address, sizeof(value));
    return value;
}

inline std::uint64_t ceiling_to_unsigned(float value) {
    if (!(value > 0.0f)) {
        return 0;
    }
    auto const ceiled = std::ceil(value);
    if (ceiled >= 18446744073709551616.0f) {
        return std::numeric_limits<std::uint64_t>::max();
    }
    return static_cast<std::uint64_t>(ceiled);
}

inline std::uint64_t floor_to_unsigned(float value) {
    if (!(value > 0.0f)) {
        return 0;
    }
    auto const floored = std::floor(value);
    if (floored >= 18446744073709551616.0f) {
        return std::numeric_limits<std::uint64_t>::max();
    }
    return static_cast<std::uint64_t>(floored);
}

inline std::uint32_t with_bit_field(std::uint32_t packed, std::uint32_t value, std::uint32_t shift, std::uint32_t width) {
    auto const mask = ((1u << width) - 1u) << shift;
    return (packed & ~mask) | ((value << shift) & mask);
}

inline std::uint32_t largest_power_of_two_below(std::uint32_t value) {
    if (value == 0) {
        return value;
    }
    std::uint32_t candidate = 1;
    std::uint32_t previous = 0;
    while (candidate != value) {
        previous = candidate;
        candidate <<= 1;
        if (candidate > value) {
            return previous & 0x7fffffff;
        }
    }
    return value;
}

inline double biased_for_rounding(double value) {
    return value + (value < 0 ? -0x1.ffffffffffffcp-2 : 0.5);
}

inline double propagating_maximum(double value, double limit) {
    if (std::isnan(value)) {
        return value;
    }
    if (std::isnan(limit)) {
        return limit;
    }
    if (value == limit) {
        return std::signbit(value) ? limit : value;
    }
    return value > limit ? value : limit;
}

inline float propagating_maximum(float value, float limit) {
    if (std::isnan(value)) {
        return value;
    }
    if (std::isnan(limit)) {
        return limit;
    }
    if (value == limit) {
        return std::signbit(value) ? limit : value;
    }
    return value > limit ? value : limit;
}

inline float propagating_minimum(float left, float right) {
    if (std::isnan(left)) {
        return left;
    }
    if (std::isnan(right)) {
        return right;
    }
    if (left == right) {
        return std::signbit(left) ? left : right;
    }
    return left < right ? left : right;
}

inline double propagating_minimum(double first, double second) {
    if (first != first) {
        return first;
    }
    if (second != second) {
        return second;
    }
    if (first == second) {
        return std::signbit(first) ? first : second;
    }
    return first < second ? first : second;
}

inline std::int32_t saturating_truncation(float value) {
    if (value != value) {
        return 0;
    }
    if (value >= 2147483648.0f) {
        return INT32_MAX;
    }
    if (value <= -2147483648.0f) {
        return INT32_MIN;
    }
    return static_cast<std::int32_t>(value);
}

inline std::int32_t saturating_truncation(double value) {
    if (value != value) {
        return 0;
    }
    if (value >= 2147483648.0) {
        return INT32_MAX;
    }
    if (value <= -2147483648.0) {
        return INT32_MIN;
    }
    return static_cast<std::int32_t>(value);
}

inline std::uint32_t saturating_unsigned_truncation(float value) {
    if (!(value > 0.0f)) {
        return 0;
    }
    if (value >= 4294967296.0f) {
        return UINT32_MAX;
    }
    return static_cast<std::uint32_t>(value);
}

inline std::uint32_t saturating_unsigned_truncation(double value) {
    if (!(value > 0.0)) {
        return 0;
    }
    if (value >= 4294967296.0) {
        return UINT32_MAX;
    }
    return static_cast<std::uint32_t>(value);
}

inline double non_negative(double value) {
    return value > 0.0 || value != value ? value : 0.0;
}

inline std::int32_t signed_divide(std::int32_t dividend, std::int32_t divisor) {
    if (divisor == 0) {
        return 0;
    }
    if (divisor == -1) {
        return static_cast<std::int32_t>(0U - static_cast<std::uint32_t>(dividend));
    }
    return dividend / divisor;
}

inline double signaling_not_a_number() {
    return std::bit_cast<double>(std::uint64_t{0x7ff0000000000001});
}

inline float signaling_not_a_number_float() {
    return std::bit_cast<float>(std::uint32_t{0x7f800001});
}

inline float finite_or_zero(float value) {
    return std::isfinite(value) ? value : 0.0f;
}

inline bool within_relative_tolerance(float value, float center, float factor) {
    auto const delta = center * factor;
    auto const lower = center - delta;
    auto const upper = delta + center;
    return lower <= value && upper >= value;
}

inline float interpolated(float from, float to, float fraction) {
    auto const remaining = 1.0f - fraction;
    return from * remaining + fraction * to;
}

inline double squared(double value) {
    return value * value;
}

inline float fractional_part(float value) {
    return value - std::floor(value);
}

inline float offset_by(float base, float scale, float direction) {
    auto const product = scale * direction;
    return base + product;
}

constexpr double radians(double degrees) {
    return degrees * (std::numbers::pi / 180.0);
}

constexpr float radians(float degrees) {
    return static_cast<float>(radians(static_cast<double>(degrees)));
}

constexpr double degrees(double radians) {
    return radians * (180.0 / std::numbers::pi);
}

}
