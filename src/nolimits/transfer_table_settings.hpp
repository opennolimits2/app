#pragma once

#include <cstddef>
#include <cstdint>

namespace nolimits {
struct TransferTableSettings {
    double table_length = 0;
    double lane_spacing = 0;
    double wait_before_drop = 3.0;
    double wait_after_drop = 3.0;
    double drop_angle = 90.0;
    std::uint32_t plug_count = 0;
    std::uint32_t transfer_count = 0;
    std::uint8_t display_structure = 0;
};
}
