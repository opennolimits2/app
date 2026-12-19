#pragma once

#include "nolimits/block_system.hpp"

namespace nolimits {
struct BlockOrderLess {
    bool operator()(BlockOrderEntry const& left, BlockOrderEntry const& right) const;
};
}
