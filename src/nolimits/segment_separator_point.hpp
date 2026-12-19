#pragma once

#include "nolimits/pick_change_flags.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track_point.hpp"

namespace nolimits {
struct SegmentSeparatorPoint;

struct SegmentSeparatorPoint : TrackPoint {
    explicit SegmentSeparatorPoint(double vertex_span_position);
    PickChangeFlags modification_flags() const override;
    SegmentSeparatorPoint* as_separator_point() override;

    Segment segment;
};
}
