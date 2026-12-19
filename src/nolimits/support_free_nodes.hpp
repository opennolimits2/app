#pragma once

#include "nolimits/park_file.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/supports.hpp"

#include <cstdint>

namespace nolimits {

constexpr std::uint32_t no_color = 0xffffffff;

inline SupportFlag support_level_flags(std::int32_t level) {
    return static_cast<SupportFlag>(static_cast<std::uint32_t>(level) << 4);
}

inline SupportBeam* add_beam_between(Supports* supports, SupportNode* start, SupportNode* end, std::int32_t type, SupportFlag flags,
                                       float first_size, float second_size, float roll) {
    return supports->add_beam(start, end, type, &flags, first_size, second_size, roll, no_color);
}

struct SupportCacheIndexScope {
    Supports* supports;
    std::int32_t previous;

    ~SupportCacheIndexScope() {
        supports->current_cache_index = previous;
    }
};

}
