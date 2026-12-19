#pragma once

#include "nolimits/arrow_4d_track_style.hpp"

#include <cstdint>

namespace nolimits {

inline bool Arrow4DTrackStyle::slot_boundary(std::int32_t slot, std::int32_t neighbor) {
    if (slot == neighbor) {
        return false;
    }
    if (slot == -1 || neighbor == -1) {
        return true;
    }
    if ((slot != TRANSPORT_DEFAULT_SLOT) == (neighbor == TRANSPORT_DEFAULT_SLOT)) {
        return true;
    }
    return (slot < DOUBLE_SPINE_SLOT) != (neighbor < DOUBLE_SPINE_SLOT);
}

}
