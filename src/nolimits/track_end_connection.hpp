#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct NLSpecialTrack;

struct TrackEndConnection {
    NLSpecialTrack const* special_track = nullptr;
    void const* connected_track = nullptr;
    std::int32_t custom_previous_connection_index = -1;
    std::int32_t custom_next_connection_index = -1;
    std::int32_t next_branch_index = -1;
    std::int32_t previous_branch_index = -1;

    bool is_empty() const {
        if (special_track != nullptr) {
            return false;
        }
        return connected_track == nullptr;
    }

    bool is_open() const;
};
}
