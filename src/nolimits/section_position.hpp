#pragma once

#include <cstdint>

namespace nolimits {
struct NLSection;

struct SectionPosition {
    std::int32_t track_index;
    std::int32_t section_index;
};

}
