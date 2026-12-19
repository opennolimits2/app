#pragma once

#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "nolimits/element.hpp"
#include "nolimits/settings.hpp"

#include <cstddef>
#include <vector>

namespace nolimits {
struct ForceSpline {
    std::vector<engine::Spline::CubicPolynomial> polynomials;
    std::vector<double> knots;
    std::size_t interval_count = 0;

    double evaluate(std::vector<engine::Spline::KeyValue> const& points, SplineInterpolationType type, double time) const;
    void rebuild(std::vector<engine::Spline::KeyValue> const& points);

private:
    static double evaluate_catmull_rom(std::vector<engine::Spline::KeyValue> const& points, double time);
};
}
