#include "nolimits/air_drag_friction_model.hpp"

namespace nolimits {
double AirDragFrictionModel::deceleration(double velocity) const {
    return velocity * velocity * quadratic + constant;
}
}
