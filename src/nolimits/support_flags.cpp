#include "nolimits/support_flags.hpp"

#include <cstdint>

namespace nolimits {

SupportFlag support_flags_from_properties(std::uint32_t properties) {
    return static_cast<SupportFlag>(properties << 4);
}

SupportFlag support_flags_from_lod(std::int32_t lod) {
    std::int32_t level = 7;
    if (lod < 7) {
        level = lod;
    }
    if (lod == 0) {
        level = 0;
    }
    auto const shifted = static_cast<std::uint32_t>(level) << 1;
    return static_cast<SupportFlag>(static_cast<std::uint32_t>(level) < 4 ? (shifted & 6) : (shifted | 8));
}

}
