#pragma once

#include "nolimits/coaster.hpp"

namespace nolimits {
struct PerBogieFrictionModel : FrictionModel {
    double constant = 0;
    double linear = 0;
    double quadratic = 0;

    double deceleration(double velocity) const override;
};
}
