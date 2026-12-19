#include "nolimits/coaster_radius_spline_data_converter.hpp"

#include "engine/waveform.hpp"
#include "nolimits/comb_spline.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::array<std::uint32_t, 2> RADIUS_COLORS = {0xff0000ff, 0xff007fff};
}

CombSplineValue CoasterRadiusSplineDataConverter::convert(TrackSampleValues const* values) const {
    CombSplineValue value;
    value.first = -values->curvature.x;
    value.second = -values->curvature.y;
    value.colors = RADIUS_COLORS;
    return value;
}
}
