#include "nolimits/coaster_time_comb_spline_data_converter.hpp"

#include "nolimits/comb_spline.hpp"

#include <array>

namespace nolimits {
CombSplineValue CoasterTimeCombSplineDataConverter::convert(TrackSampleValues const* values) const {
    CombSplineValue value;
    auto const ride_time = values->ride_time;
    value.first = 0;
    value.second = ride_time;
    auto const color = ride_time < 0.0 ? 0xff0000ff : 0xff00ff00;
    value.colors = {color, color};
    return value;
}
}
