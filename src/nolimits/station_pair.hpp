#pragma once

#include <cstddef>
#include <cstdint>

namespace nolimits {
struct NLSection;

struct StationPair {
    NLSection* first = nullptr;
    NLSection* second = nullptr;
    std::int32_t segment_count = 0;
};
}
