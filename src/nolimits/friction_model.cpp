#include "nolimits/linear_drag_friction_model.hpp"

#include "nolimits/air_drag_friction_model.hpp"
#include "nolimits/per_bogie_friction_model.hpp"

#include <cmath>

namespace nolimits {
namespace {
double three_term_deceleration(double constant, double linear, double quadratic, double velocity) {
    return velocity * velocity * quadratic + (std::fabs(velocity) * linear + constant);
}
}

double PerBogieFrictionModel::deceleration(double velocity) const {
    return three_term_deceleration(constant, linear, quadratic, velocity);
}

double LinearDragFrictionModel::deceleration(double velocity) const {
    return three_term_deceleration(constant, linear, quadratic, velocity);
}
}
