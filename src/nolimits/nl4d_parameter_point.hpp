#pragma once

#include "nolimits/pick_change_flags.hpp"
#include "nolimits/track_point.hpp"

namespace nolimits {
struct NL4DParameterPoint;

struct NL4DParameterPoint : TrackPoint {
    NL4DParameterPoint(double vertex_span_position, double parameter);
    PickChangeFlags modification_flags() const override;
    NL4DParameterPoint* as_four_dimensional_parameter_point() override;

    double parameter = 0;
};
}
