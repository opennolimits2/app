#pragma once

#include "nolimits/coaster.hpp"

namespace nolimits {
struct AirDragFrictionModel : FrictionModel {
    double constant = 0;
    double quadratic = 0;

    double deceleration(double velocity) const override;
};
}
