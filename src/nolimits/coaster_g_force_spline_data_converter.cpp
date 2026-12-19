#include "nolimits/coaster_g_force_spline_data_converter.hpp"

#include "nolimits/comb_spline.hpp"
#include "nolimits/g_force_color.hpp"

#include <array>

namespace nolimits {
CombSplineValue CoasterGForceSplineDataConverter::convert(TrackSampleValues const* values) const {
    CombSplineValue value;
    value.colors[0] = lateral_g_force_color(values->lateral_acceleration);
    value.colors[1] = vertical_g_force_color(values->vertical_acceleration);
    value.first = -values->lateral_acceleration;
    value.second = -values->vertical_acceleration;
    return value;
}
}
