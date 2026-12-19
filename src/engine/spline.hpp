#pragma once

#include "engine/quaternion.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::Spline {

constexpr double small_magnitude_bound = 0x1p-22;

struct CubicPolynomial {
    double cubic = 0;
    double quadratic = 0;
    double linear = 0;
    double constant = 0;

    double evaluate(double offset) const;
};

struct KeyValue {
    double key = 0;
    double value = 0;
};

template <typename Real>
using ControlPoints = std::array<Vector3<Real>, 4>;

double evaluate_interpolating_spline(std::size_t interval_count, double const* knots, CubicPolynomial const* polynomials, double position);

bool build_interpolating_spline(std::size_t interval_count, double const* knots, double const* values, std::int32_t start_condition,
                                std::int32_t end_condition, CubicPolynomial* polynomials, double start_value, double end_value);

std::int32_t build_interpolating_spline_control_points(std::int32_t dimension, std::int32_t interval_count, double const* knots,
                                                       void const* points, std::int32_t stride, std::int32_t start_condition,
                                                       double const* start_tangent, std::int32_t end_condition, double const* end_tangent,
                                                       double* control_points);

template <int degree, typename Value>
Value evaluate_de_boor(Value const* points, double const* knots, double position);

void evaluate_cubic_de_boor(Vector4<double> const* points, double const* knots, double position, Vector4<double>& result);

template <typename Real>
Real fade_cubic_with_clamp(Real position);

template <typename Real>
Real fade_quintic_with_clamp(Real position);

template <typename Real>
Real interpolate_hermite(Real position, Real from, Real to, Real tangent_at_from, Real tangent_at_to);

template <typename Real>
void interpolate_hermite_vector(Real position, Vector3<Real> const& from, Vector3<Real> const& to, Vector3<Real> const& tangent_at_from,
                                Vector3<Real> const& tangent_at_to, Vector3<Real>& result);

double interpolate_monotone_catmull_rom(double position, double before, double from, double to, double after);

Vector3<double> evaluate_cubic_bezier(ControlPoints<double> const& points, double position);

void estimate_bisector_tangents(ControlPoints<double> const& points, Vector3<double>& tangent_at_second, Vector3<double>& tangent_at_third);

void estimate_hermite_tangents(ControlPoints<double> const& points, Vector3<double>& tangent_at_second, Vector3<double>& tangent_at_third);

double interpolate_nonuniform_catmull_rom(bool zero_start_tangent, bool zero_end_tangent, std::array<double, 4> const& values, double position,
                                          double previous_spacing, double spacing, double next_spacing);

void bezier_from_hermite(Vector3<double> const& from, Vector3<double> const& to, Vector3<double> const& tangent_at_from,
                         Vector3<double> const& tangent_at_to, ControlPoints<double>& points);

double estimate_cubic_bezier_length(ControlPoints<double> const& points, std::int32_t maximum_depth, std::int32_t depth, double tolerance);

void interpolate_squad(double position, Quaternion<double> const& before, Quaternion<double> const& from, Quaternion<double> const& to,
                       Quaternion<double> const& after, Quaternion<double>& result);

double interpolate_linear_pairs(int count, KeyValue const* pairs, double position);

double interpolate_catmull_rom_pairs(int count, KeyValue const* pairs, double position);

}
