#pragma once

#include "nolimits/track_point.hpp"

namespace nolimits {
struct VertexSpanPositionLess {
    bool operator()(TrackPoint* const& left, TrackPoint* const& right) const {
        return left->vertex_span_position < right->vertex_span_position;
    }
};
}
