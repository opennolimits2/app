#pragma once

#include "nolimits/coaster_spline_data_converter.hpp"
#include "nolimits/comb_spline.hpp"
#include "nolimits/track_sample_visitors.hpp"

namespace nolimits {
struct CoasterTimeCombSplineDataConverter : CoasterSplineDataConverter {
    CombSplineValue convert(TrackSampleValues const* values) const override;
};
}
