#include "nolimits/coaster_speed_spline_data_converter.hpp"

#include "nolimits/comb_spline.hpp"

#include <array>

namespace nolimits {
CombSplineValue CoasterSpeedSplineDataConverter::convert(TrackSampleValues const* values) const {
    CombSplineValue value;
    auto const speed = values->speed;
    value.first = 0;
    value.second = speed;
    auto const color = speed < 0.0 ? 0xff0000ff : 0xff00ff00;
    value.colors = {color, color};
    return value;
}
}
