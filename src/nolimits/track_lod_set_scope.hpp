#pragma once

#include "nolimits/track_lod_set.hpp"

namespace nolimits {
struct TrackLodSetScope {
    TrackLodSet instance;

    explicit TrackLodSetScope(bool for_movable_branch) : instance(for_movable_branch) {
    }

    TrackLodSet& set() {
        return instance;
    }
};
}
