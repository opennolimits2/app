#include "nolimits/coaster_comb_spline_max_time.hpp"

#include "engine/scalar_math.hpp"
#include "nolimits/edit_object.hpp"

namespace nolimits {
void CoasterCombSplineMaxTime::consume(TrackSampleValues const* values, engine::Matrix4x3rm<double> const*) {
    auto const upper = engine::propagating_maximum(values->ride_time, 0.0);
    maximum = maximum < upper ? upper : maximum;
    auto const lower = engine::propagating_minimum(values->ride_time, 0.0);
    minimum = lower < minimum ? lower : minimum;
}
}
