#pragma once

#include <cstdint>

namespace engine {

double fast_atof(char const* text);

constexpr bool is_digit(std::uint8_t character) {
    return character >= '0' && character <= '9';
}
}
