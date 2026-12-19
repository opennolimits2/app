#pragma once

#include "nolimits/main.hpp"

namespace nolimits {
struct CloserHaloLight {
    bool operator()(HaloLightCandidate const& left, HaloLightCandidate const& right) const {
        return left.squared_distance < right.squared_distance;
    }
};
}
