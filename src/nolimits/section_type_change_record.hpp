#pragma once

#include "nolimits/section.hpp"

#include <cstdint>

namespace nolimits {
struct SectionTypeChangeRecord {
    std::int32_t track_index = 0;
    std::int32_t section_index = 0;
    SectionSettings settings;

    NLSection* section_in(NLCoaster const& coaster) const;
};
}
