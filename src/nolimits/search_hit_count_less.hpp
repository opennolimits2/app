#pragma once

#include "nolimits/help_search.hpp"

namespace nolimits {
struct SearchHitCountLess {
    bool operator()(SearchHit const& left, SearchHit const& right) const {
        return left.count < right.count;
    }
};
}
