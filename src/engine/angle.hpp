#pragma once

#include "engine/vector.hpp"

namespace engine {

double wrap_radians(double angle, bool signed_range);

double wrap_degrees(double angle, bool signed_range);

double radians_difference(double angle, double reference);

void polar_offset(double& sideways, double& forwards, double angle, double distance);

template <typename Real>
double angle_between(Vector3<Real> const& first, Vector3<Real> const& second, bool normalized);

}
