#pragma once

#include "nolimits/track_interval.hpp"

namespace nolimits {
struct FirstVertexIndexLess {
    bool operator()(TrackInterval const& left, TrackInterval const& right) const {
        return left.first_vertex_index < right.first_vertex_index;
    }
};
}
