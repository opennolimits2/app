#include "engine/collada/number_list.hpp"

#include "engine/fast_atof.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace engine::collada {

namespace {

constexpr std::uint32_t uppercased(char character) {
    return static_cast<std::uint8_t>(character) & 0xffffffdfu;
}

bool parse_general(char const* text, std::size_t length, std::vector<char>& buffer, double& value) {
    if (buffer.size() <= length) {
        buffer.resize(length + 1);
    }
    for (std::size_t index = 0; index < length; ++index) {
        auto const character = static_cast<std::uint8_t>(text[index]);
        auto const offset = static_cast<std::uint32_t>(character) - 0x2bu;
        auto const accepted = is_digit(character) || (offset <= 0x3a && ((1ull << offset) & 0x040000000400000dull) != 0);
        if (!accepted) {
            return false;
        }
        buffer[index] = static_cast<char>(character);
    }
    buffer[length] = 0;
    value = fast_atof(buffer.data());
    return true;
}

}

bool parse_double(char const* text, std::size_t length, std::vector<char>& buffer, double& value) {
    if (length == 0) {
        return false;
    }
    if (length == 1 && is_digit(static_cast<std::uint8_t>(text[0]))) {
        value = static_cast<double>(static_cast<std::uint8_t>(text[0]) - 0x30);
        return true;
    }
    if (length == 3) {
        auto const first = uppercased(text[0]);
        auto const second = uppercased(text[1]);
        auto const third = uppercased(text[2]);
        if (first == 'N' && second == 'A' && third == 'N') {
            value = std::bit_cast<double>(0x7ff0000000000001ull);
            return true;
        }
        if (first == 'I' && second == 'N' && third == 'F') {
            value = std::numeric_limits<double>::infinity();
            return true;
        }
    }
    if (length == 4 && text[0] == '-' && uppercased(text[1]) == 'I' && uppercased(text[2]) == 'N' && uppercased(text[3]) == 'F') {
        value = -std::numeric_limits<double>::infinity();
        return true;
    }
    return parse_general(text, length, buffer, value);
}

bool parse_doubles(char const* text, std::size_t count, std::vector<char>& buffer, double* values) {
    for (std::size_t index = 0; index < count; ++index) {
        while (static_cast<std::uint8_t>(*text) <= 0x20) {
            if (*text == 0) {
                return false;
            }
            ++text;
        }
        std::size_t length = 0;
        std::uint8_t character;
        do {
            character = static_cast<std::uint8_t>(text[length + 1]);
            ++length;
        } while (character > 0x20);
        if (!parse_double(text, length, buffer, values[index])) {
            return false;
        }
        text += length;
    }
    return true;
}

}
