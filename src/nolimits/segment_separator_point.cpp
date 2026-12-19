#include "nolimits/segment_separator_point.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"

namespace nolimits {
SegmentSeparatorPoint::SegmentSeparatorPoint(double vertex_span_position) : TrackPoint(vertex_span_position, false) {
}

SegmentSeparatorPoint* SegmentSeparatorPoint::as_separator_point() {
    return this;
}

PickChangeFlags SegmentSeparatorPoint::modification_flags() const {
    return {.flags = 0x200};
}
}
