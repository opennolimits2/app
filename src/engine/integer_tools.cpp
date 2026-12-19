#include "engine/integer_tools.hpp"

#include <cstdint>

namespace engine::Tools {

std::int32_t significant_bits(std::uint32_t value) {
    std::int32_t bits = 0;
    while (value != 0) {
        bits = bits + 1;
        value = value >> 1;
    }
    return bits;
}

bool product_fits_in_32_bits(std::uint32_t first, std::uint32_t second) {
    return significant_bits(first) + significant_bits(second) <= 32;
}

}
