#include "nolimits/nl4d_parameter_point.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"

namespace nolimits {
NL4DParameterPoint::NL4DParameterPoint(double vertex_span_position, double parameter) : TrackPoint(vertex_span_position, true), parameter(parameter) {
}

NL4DParameterPoint* NL4DParameterPoint::as_four_dimensional_parameter_point() {
    return this;
}

PickChangeFlags NL4DParameterPoint::modification_flags() const {
    return {.flags = 0x400};
}
}
