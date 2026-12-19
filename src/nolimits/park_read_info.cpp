#include "nolimits/park_read_chunks.hpp"

#include <cstdint>

namespace nolimits {

std::uint8_t& legacy_park_first_threshold() {
    static std::uint8_t older_than_threshold = 0;
    return older_than_threshold;
}
}
