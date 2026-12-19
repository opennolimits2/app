#include "engine/spline.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace engine::Spline {
namespace {
double blend(double weight, double near, double far) {
    return weight * near + (1.0 - weight) * far;
}

Vector4<double> blend(double weight, Vector4<double> const& near, Vector4<double> const& far) {
    return {
        .x = weight * near.x + (1.0 - weight) * far.x,
        .y = weight * near.y + (1.0 - weight) * far.y,
        .z = weight * near.z + (1.0 - weight) * far.z,
        .w = weight * near.w + (1.0 - weight) * far.w,
    };
}

template <typename Real>
struct HermiteWeights {
    Real from = 0;
    Real tangent_at_from = 0;
    Real tangent_at_to = 0;
    Real to = 0;
};

template <typename Real>
HermiteWeights<Real> hermite_weights(Real position) {
    auto squared = position * position;
    auto cubed = squared * position;
    return {
        .from = cubed * 2 + squared * -3 + 1,
        .tangent_at_from = squared * -2 + cubed + position,
        .tangent_at_to = cubed - squared,
        .to = squared * 3 + cubed * -2,
    };
}
}

double CubicPolynomial::evaluate(double offset) const {
    auto offset_squared = offset * offset;
    auto offset_cubed = offset * offset_squared;
    return constant + (linear * offset + (cubic * offset_cubed + quadratic * offset_squared));
}

double evaluate_interpolating_spline(std::size_t interval_count, double const* knots, CubicPolynomial const* polynomials, double position) {
    if (interval_count == 0) {
        return 0;
    }
    std::size_t interval = 0;
    auto clamped_position = position;
    if (knots[0] >= position) {
        clamped_position = knots[0];
    } else if (knots[interval_count] <= position) {
        interval = interval_count - 1;
        clamped_position = knots[interval_count];
    } else {
        auto upper = interval_count;
        while (upper > interval + 1) {
            auto middle = interval + (upper - interval) / 2;
            if (knots[middle] > position) {
                upper = middle;
            } else {
                interval = middle;
            }
        }
    }
    return polynomials[interval].evaluate(clamped_position - knots[interval]);
}

template <int degree, typename Value>
Value evaluate_de_boor(Value const* points, double const* knots, double position) {
    std::array<Value, degree + 1> blended;
    std::copy_n(points, blended.size(), blended.begin());
    for (int level = 1; level <= degree; ++level) {
        for (int index = 0; index + level <= degree; ++index) {
            auto weight = (knots[index + degree] - position) / (knots[index + degree] - knots[index + level - 1]);
            blended[index] = blend(weight, blended[index], blended[index + 1]);
        }
    }
    return blended[0];
}

template double evaluate_de_boor<2, double>(double const* points, double const* knots, double position);

void evaluate_cubic_de_boor(Vector4<double> const* points, double const* knots, double position, Vector4<double>& result) {
    result = evaluate_de_boor<3>(points, knots, position);
}

template <typename Real>
Real fade_cubic_with_clamp(Real position) {
    if (position >= 1) {
        return 1;
    }
    if (position <= 0) {
        return 0;
    }
    return position * position * (position * -2 + 3);
}

template float fade_cubic_with_clamp<float>(float position);

template <typename Real>
Real fade_quintic_with_clamp(Real position) {
    if (position >= 1) {
        return 1;
    }
    if (position <= 0) {
        return 0;
    }
    return position * position * position * (position * (position * 6 - 15) + 10);
}

template float fade_quintic_with_clamp<float>(float position);
template double fade_quintic_with_clamp<double>(double position);

template <typename Real>
Real interpolate_hermite(Real position, Real from, Real to, Real tangent_at_from, Real tangent_at_to) {
    auto weights = hermite_weights(position);
    return weights.from * from + weights.tangent_at_from * tangent_at_from + weights.tangent_at_to * tangent_at_to + weights.to * to;
}

template float interpolate_hermite<float>(float position, float from, float to, float tangent_at_from, float tangent_at_to);
template double interpolate_hermite<double>(double position, double from, double to, double tangent_at_from, double tangent_at_to);

template <typename Real>
void interpolate_hermite_vector(Real position, Vector3<Real> const& from, Vector3<Real> const& to, Vector3<Real> const& tangent_at_from,
                                Vector3<Real> const& tangent_at_to, Vector3<Real>& result) {
    auto weights = hermite_weights(position);
    result = from * weights.from + tangent_at_from * weights.tangent_at_from + tangent_at_to * weights.tangent_at_to + to * weights.to;
}

template void interpolate_hermite_vector<float>(float position, Vector3<float> const& from, Vector3<float> const& to,
                                                Vector3<float> const& tangent_at_from, Vector3<float> const& tangent_at_to,
                                                Vector3<float>& result);
template void interpolate_hermite_vector<double>(double position, Vector3<double> const& from, Vector3<double> const& to,
                                                 Vector3<double> const& tangent_at_from, Vector3<double> const& tangent_at_to,
                                                 Vector3<double>& result);

double interpolate_monotone_catmull_rom(double position, double before, double from, double to, double after) {
    auto tangent_at_from = 0.0;
    auto tangent_at_to = 0.0;
    auto rise = to - from;
    if (rise != 0) {
        tangent_at_from = (to - before) * 0.5;
        tangent_at_to = (after - from) * 0.5;
        auto start_slope = tangent_at_from / rise;
        auto end_slope = tangent_at_to / rise;
        auto slope_sum = start_slope + end_slope + -2.0;
        auto start_excess = start_slope * 2.0 + end_slope + -3.0;
        auto end_excess = end_slope * 2.0 + start_slope + -3.0;
        if (!(slope_sum <= 0) && !(start_excess <= 0) && !(end_excess <= 0) &&
            start_slope + start_excess * start_excess / (slope_sum * -3.0) < 0) {
            auto scale = std::pow(start_slope * start_slope + end_slope * end_slope, -0.5) * 3.0;
            tangent_at_from = tangent_at_from * scale;
            tangent_at_to = tangent_at_to * scale;
        }
    }
    return interpolate_hermite(position, from, to, tangent_at_from, tangent_at_to);
}

Vector3<double> evaluate_cubic_bezier(ControlPoints<double> const& points, double position) {
    auto position_squared = position * position;
    auto position_cubed = position_squared * position;
    auto remaining = 1.0 - position;
    auto remaining_squared = remaining * remaining;
    auto remaining_cubed = remaining * remaining_squared;
    auto second_weight = position * 3.0 * remaining_squared;
    auto third_weight = remaining * (position_squared * 3.0);
    return {
        .x = remaining_cubed * points[0].x + second_weight * points[1].x + third_weight * points[2].x + position_cubed * points[3].x,
        .y = remaining_cubed * points[0].y + second_weight * points[1].y + third_weight * points[2].y + position_cubed * points[3].y,
        .z = remaining_cubed * points[0].z + second_weight * points[1].z + third_weight * points[2].z + position_cubed * points[3].z,
    };
}

void estimate_bisector_tangents(ControlPoints<double> const& points, Vector3<double>& tangent_at_second, Vector3<double>& tangent_at_third) {
    auto incoming = points[1] - points[0];
    auto middle = points[2] - points[1];
    auto outgoing = points[3] - points[2];
    auto middle_length = length(middle);
    auto scale = middle_length < negligible_magnitude<double> ? 0.0 : middle_length;
    tangent_at_second = normalized(normalized(middle) + normalized(incoming)) * scale;
    tangent_at_third = normalized(normalized(outgoing) + normalized(middle)) * scale;
}

void estimate_hermite_tangents(ControlPoints<double> const& points, Vector3<double>& tangent_at_second, Vector3<double>& tangent_at_third) {
    auto incoming = points[1] - points[0];
    auto middle = points[2] - points[1];
    auto outgoing = points[3] - points[2];
    auto incoming_length = length(incoming);
    auto middle_length = length(middle);
    auto outgoing_length = length(outgoing);
    auto shared = Vector3<double>{};
    if (middle_length >= small_magnitude_bound) {
        shared = middle * 0.5;
    }
    tangent_at_second = shared;
    tangent_at_third = shared;
    if (incoming_length >= small_magnitude_bound) {
        tangent_at_second = incoming * 0.5 * (middle_length / incoming_length) + tangent_at_second;
    }
    if (outgoing_length >= small_magnitude_bound) {
        tangent_at_third = outgoing * 0.5 * (middle_length / outgoing_length) + tangent_at_third;
    }
}

double interpolate_nonuniform_catmull_rom(bool zero_start_tangent, bool zero_end_tangent, std::array<double, 4> const& values, double position,
                                          double previous_spacing, double spacing, double next_spacing) {
    auto middle_difference = values[2] - values[1];
    auto end_difference = values[3] - values[2];
    auto tangent_at_from = zero_start_tangent ? 0.0 : middle_difference;
    if (previous_spacing >= small_magnitude_bound) {
        tangent_at_from = ((values[1] - values[0]) * (spacing / previous_spacing) + middle_difference) * 0.5;
    }
    auto tangent_at_to = zero_end_tangent ? 0.0 : middle_difference;
    if (next_spacing >= small_magnitude_bound) {
        tangent_at_to = (end_difference * (spacing / next_spacing) + middle_difference) * 0.5;
    }
    return interpolate_hermite(position, values[1], values[2], tangent_at_from, tangent_at_to);
}

void bezier_from_hermite(Vector3<double> const& from, Vector3<double> const& to, Vector3<double> const& tangent_at_from,
                         Vector3<double> const& tangent_at_to, ControlPoints<double>& points) {
    points = {from, from + tangent_at_from / 3.0, to - tangent_at_to / 3.0, to};
}

double estimate_cubic_bezier_length(ControlPoints<double> const& points, std::int32_t maximum_depth, std::int32_t depth, double tolerance) {
    auto polygon_length = 0.0;
    for (std::size_t point = 1; point < points.size(); ++point) {
        polygon_length = polygon_length + length(points[point] - points[point - 1]);
    }
    auto const chord_length = length(points[3] - points[0]);
    if (polygon_length - chord_length <= tolerance || (maximum_depth > 0 && depth == maximum_depth)) {
        return chord_length * 0.5 + polygon_length * 0.5;
    }
    auto midpoint = [](Vector3<double> const& first, Vector3<double> const& second) {
        return first * 0.5 + second * 0.5;
    };
    auto const leading = midpoint(points[0], points[1]);
    auto const middle = midpoint(points[2], points[1]);
    auto const trailing = midpoint(points[3], points[2]);
    auto const leading_inner = midpoint(leading, middle);
    auto const trailing_inner = midpoint(trailing, middle);
    auto const split = midpoint(leading_inner, trailing_inner);
    ControlPoints<double> const leading_half = {points[0], leading, leading_inner, split};
    ControlPoints<double> const trailing_half = {split, trailing_inner, trailing, points[3]};
    auto const leading_length = estimate_cubic_bezier_length(leading_half, maximum_depth, depth + 1, tolerance);
    return leading_length + estimate_cubic_bezier_length(trailing_half, maximum_depth, depth + 1, tolerance);
}

void interpolate_squad(double position, Quaternion<double> const& before, Quaternion<double> const& from, Quaternion<double> const& to,
                       Quaternion<double> const& after, Quaternion<double>& result) {
    Quaternion<double> from_control;
    from_control.set_squad_control_point(before, from, to);
    Quaternion<double> to_control;
    to_control.set_squad_control_point(from, to, after);
    result.squad(position, from, from_control, to_control, to);
}

double interpolate_linear_pairs(int count, KeyValue const* pairs, double position) {
    if (count < 1) {
        return 0;
    }
    if (count == 1) {
        return pairs[0].value;
    }
    auto lower_index = -1;
    auto upper_index = -1;
    auto lower_key = 0.0;
    auto upper_key = 0.0;
    for (auto index = 0; index < count; ++index) {
        auto key = pairs[index].key;
        if (!(key <= position)) {
            if (key < upper_key || upper_index == -1) {
                upper_key = key;
                upper_index = index;
            }
        } else if (key > lower_key || lower_index == -1) {
            lower_key = key;
            lower_index = index;
        }
    }
    if (lower_index == -1 && upper_index == -1) {
        return pairs[0].value;
    }
    if (lower_index == -1) {
        return pairs[upper_index].value;
    }
    if (upper_index == -1) {
        return pairs[lower_index].value;
    }
    auto const& lower = pairs[lower_index];
    auto const& upper = pairs[upper_index];
    auto span = upper.key - lower.key;
    if (span < small_magnitude_bound) {
        return lower.value;
    }
    auto fraction = (position - lower.key) / span;
    return lower.value * (1.0 - fraction) + fraction * upper.value;
}

double interpolate_catmull_rom_pairs(int count, KeyValue const* pairs, double position) {
    if (count < 1) {
        return count == 0 ? 0.0 : pairs[0].value;
    }
    auto index = -1;
    if (pairs[0].key <= position) {
        index = count - 1;
        for (auto candidate = 1; candidate < count; ++candidate) {
            if (!(pairs[candidate].key <= position)) {
                index = candidate - 1;
                break;
            }
        }
    }
    if (index == -1) {
        return pairs[0].value;
    }
    auto next = index + 1 < count ? index + 1 : index;
    auto spacing = pairs[next].key - pairs[index].key;
    if (!(spacing >= small_magnitude_bound)) {
        return pairs[index].value;
    }
    auto previous = index > 0 ? index - 1 : index;
    auto after = index + 2 < count ? index + 2 : next;
    auto fraction = (position - pairs[index].key) / spacing;
    auto previous_spacing = pairs[index].key - pairs[previous].key;
    auto next_spacing = pairs[after].key - pairs[next].key;
    auto middle_difference = pairs[next].value - pairs[index].value;
    auto tangent_at_from = 0.0;
    if (previous_spacing >= small_magnitude_bound) {
        tangent_at_from = ((pairs[index].value - pairs[previous].value) * (spacing / previous_spacing) + middle_difference) * 0.5;
    }
    auto tangent_at_to = 0.0;
    if (next_spacing >= small_magnitude_bound) {
        tangent_at_to = ((pairs[after].value - pairs[next].value) * (spacing / next_spacing) + middle_difference) * 0.5;
    }
    return interpolate_hermite(fraction, pairs[index].value, pairs[next].value, tangent_at_from, tangent_at_to);
}
}
