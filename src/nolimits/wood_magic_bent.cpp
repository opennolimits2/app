#include "nolimits/wood_magic_bent.hpp"

#include "engine/scalar_math.hpp"

#include <cmath>

namespace nolimits {
float WoodMagicBent::brace_slope(float numerator) const {
    return numerator / std::sin(std::fabs(rotation));
}
}
