#include "engine/angle.hpp"

#include "engine/linear_algebra.hpp"

#include <cmath>
#include <numbers>

namespace engine {

void polar_offset(double& sideways, double& forwards, double angle, double distance) {
    auto const sine = std::sin(angle);
    auto const cosine = std::cos(angle);
    sideways = sine * distance;
    forwards = cosine * -distance;
}

double wrap_radians(double angle, bool signed_range) {
    constexpr auto half_turn = std::numbers::pi;
    constexpr auto full_turn = 2 * std::numbers::pi;
    if (signed_range) {
        if (angle >= -half_turn && angle < half_turn) {
            return angle;
        }
    } else if (angle >= 0 && angle < full_turn) {
        return angle;
    }
    if (std::fabs(angle) > 64 * half_turn) {
        angle = std::fmod(angle, full_turn);
        if (angle < 0) {
            angle = angle + full_turn;
        }
    } else {
        while (angle >= full_turn) {
            angle = angle - full_turn;
        }
        while (angle < 0) {
            angle = angle + full_turn;
        }
    }
    if (!signed_range || !(angle >= half_turn)) {
        return angle;
    }
    angle = angle - full_turn;
    if (angle < -half_turn) {
        return -half_turn;
    }
    return angle;
}

double wrap_degrees(double angle, bool signed_range) {
    constexpr auto half_turn = 180.0;
    constexpr auto full_turn = 360.0;
    if (std::fabs(angle) > 64 * full_turn) {
        angle = std::fmod(angle, full_turn);
        if (angle < 0) {
            angle = angle + full_turn;
        }
    } else {
        while (angle > full_turn) {
            angle = angle - full_turn;
        }
        while (angle < 0) {
            angle = angle + full_turn;
        }
    }
    if (signed_range && angle >= half_turn) {
        return angle - full_turn;
    }
    return angle;
}

template <typename Real>
double angle_between(Vector3<Real> const& first, Vector3<Real> const& second, bool normalized) {
    auto cosine = static_cast<double>(dot(first, second));
    if (!normalized) {
        auto squared_lengths = dot(first, first) * dot(second, second);
        if (squared_lengths < static_cast<Real>(0x1p-126)) {
            return 0;
        }
        cosine = cosine / std::sqrt(static_cast<double>(squared_lengths));
    }
    if (cosine >= 1) {
        return 0;
    }
    if (cosine <= -1) {
        return std::numbers::pi;
    }
    return std::acos(cosine);
}

template double angle_between<float>(Vector3<float> const& first, Vector3<float> const& second, bool normalized);
template double angle_between<double>(Vector3<double> const& first, Vector3<double> const& second, bool normalized);

double radians_difference(double angle, double reference) {
    auto const difference = wrap_radians(angle, false) - wrap_radians(reference, false);
    if (!(difference <= std::numbers::pi)) {
        return difference + -2 * std::numbers::pi;
    }
    if (difference < -std::numbers::pi) {
        return difference + 2 * std::numbers::pi;
    }
    return difference;
}

}
