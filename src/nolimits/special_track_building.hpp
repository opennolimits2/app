#pragma once

#include <cstddef>
#include <cstdint>

namespace nolimits {
struct SpecialTrackBuilding {
    std::int32_t track_slot = -1;
    float extent_x = 0;
    float extent_z = 0;
    float mount_height = 0;
    float offset_x = 0;
    float offset_y = 0;
    float offset_z = 0;
    bool track_mount = false;
    bool inverted = false;
    bool wooden_track = false;
    bool valid = false;
};
}
