#pragma once

#include <cstdint>
#include <span>

namespace engine {

struct CombiningClassRange {
    std::uint32_t first = 0;
    std::uint32_t last = 0;
    std::uint8_t combining_class = 0;
};

struct CanonicalDecomposition {
    std::uint32_t code_point = 0;
    std::uint32_t first = 0;
    std::uint32_t second = 0;
};

struct CanonicalComposition {
    std::uint32_t first = 0;
    std::uint32_t second = 0;
    std::uint32_t composite = 0;
};

extern std::span<CombiningClassRange const> const combining_class_ranges;
extern std::span<CanonicalDecomposition const> const canonical_decompositions;
extern std::span<CanonicalComposition const> const canonical_compositions;

}
