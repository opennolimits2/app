#include "nolimits/environment_background_layer.hpp"

namespace nolimits {
void EnvironmentBackgroundLayer::copy_values(EnvironmentBackgroundLayer const& source) {
    height_trapezoid = source.height_trapezoid;
    slope_trapezoid = source.slope_trapezoid;
    coverage = source.coverage;
    noise = source.noise;
    noise_detail = source.noise_detail;
    repeats = source.repeats;
}
}
