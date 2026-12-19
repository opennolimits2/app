#pragma once

#include "nolimits/comb_spline.hpp"
#include "nolimits/track_sample_visitors.hpp"

namespace nolimits {
struct CoasterSplineDataConverter {
    virtual ~CoasterSplineDataConverter() = default;
    virtual CombSplineValue convert(TrackSampleValues const* values) const = 0;
};
}
