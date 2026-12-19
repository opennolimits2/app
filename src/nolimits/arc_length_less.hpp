#pragma once

#include "nolimits/track_point.hpp"

namespace nolimits {
struct ArcLengthLess {
    bool operator()(FourDimensionalKey const& left, FourDimensionalKey const& right) const {
        return left.arc_length < right.arc_length;
    }
};
}
