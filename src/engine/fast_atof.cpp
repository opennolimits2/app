#include "engine/fast_atof.hpp"

#include <cstdint>

namespace engine {

double fast_atof(char const* text) {
    while (*text == ' ' || *text == '\t') {
        ++text;
    }
    auto sign = 1.0;
    if (*text == '-') {
        sign = -1.0;
        ++text;
    } else if (*text == '+') {
        ++text;
    }
    auto value = 0.0;
    auto character = static_cast<std::uint8_t>(*text);
    while (is_digit(character)) {
        value = value * 10.0 + static_cast<double>(character - 0x30);
        character = static_cast<std::uint8_t>(*++text);
    }
    if (character == '.') {
        character = static_cast<std::uint8_t>(*++text);
        auto divisor = 10.0;
        while (is_digit(character)) {
            value += static_cast<double>(character - 0x30) / divisor;
            divisor *= 10.0;
            character = static_cast<std::uint8_t>(*++text);
        }
    }
    auto scale = 1.0;
    if ((character | 0x20) != 'e') {
        return sign * (value * scale);
    }
    auto const following = static_cast<std::uint8_t>(text[1]);
    auto const has_sign = following == '-' || following == '+';
    auto digits = text + (has_sign ? 2 : 1);
    std::uint32_t exponent = 0;
    auto digit = static_cast<std::uint8_t>(*digits);
    while (is_digit(digit)) {
        exponent = exponent * 10 + (digit - 0x30u);
        digit = static_cast<std::uint8_t>(*++digits);
    }
    if (exponent >= 0x134) {
        exponent = 0x134;
    }
    while (exponent >= 50) {
        scale *= 1e50;
        exponent -= 50;
    }
    while (exponent >= 8) {
        scale *= 1e8;
        exponent -= 8;
    }
    while (exponent != 0) {
        scale *= 10.0;
        --exponent;
    }
    if (following == '-') {
        return sign * (value / scale);
    }
    return sign * (value * scale);
}

}
