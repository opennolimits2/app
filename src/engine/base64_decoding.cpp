#include "engine/base64_decoding.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine {

namespace {

constexpr std::string_view ALPHABET = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=";
constexpr std::size_t PADDING_INDEX = 0x40;
constexpr std::uint8_t FIRST_VISIBLE_CHARACTER = 0x21;
constexpr std::uint32_t bits_per_character = 6;
constexpr std::uint32_t bits_per_group = 24;
constexpr std::uint32_t BITS_BEFORE_DOUBLE_PADDING = 12;
constexpr std::uint32_t ENCODED_LINE_LENGTH = 0x4c;
constexpr char PADDING_CHARACTER = 0x3d;

bool only_white_space_remains(char const* cursor) {
    for (; *cursor != 0; ++cursor) {
        if (static_cast<std::uint8_t>(*cursor) >= FIRST_VISIBLE_CHARACTER) {
            return false;
        }
    }
    return true;
}

void push_encoded(std::string& text, std::uint32_t& column, char character) {
    if (column == ENCODED_LINE_LENGTH) {
        text.push_back('\n');
        column = 0;
    }
    text.push_back(character);
    ++column;
}

}

bool decode_base64(char const* text, std::vector<std::uint8_t>& bytes) {
    bytes.clear();
    std::uint32_t accumulator = 0;
    std::uint32_t bit_count = 0;
    auto const* cursor = text;
    while (true) {
        auto const character = static_cast<std::uint8_t>(*cursor);
        if (character == 0) {
            return bit_count == 0;
        }
        ++cursor;
        if (character < FIRST_VISIBLE_CHARACTER) {
            continue;
        }
        auto const index = ALPHABET.find(static_cast<char>(character));
        if (index == std::string_view::npos) {
            return false;
        }
        if (index != PADDING_INDEX) {
            accumulator = static_cast<std::uint32_t>(index) | (accumulator << bits_per_character);
            bit_count += bits_per_character;
            if (bit_count != bits_per_group) {
                continue;
            }
            bytes.push_back(static_cast<std::uint8_t>(accumulator >> 16));
            bytes.push_back(static_cast<std::uint8_t>(accumulator >> 8));
            bytes.push_back(static_cast<std::uint8_t>(accumulator));
            accumulator = 0;
            bit_count = 0;
            continue;
        }
        if (*cursor == '=') {
            if (bit_count != BITS_BEFORE_DOUBLE_PADDING) {
                return false;
            }
            accumulator <<= BITS_BEFORE_DOUBLE_PADDING;
            bytes.push_back(static_cast<std::uint8_t>(accumulator >> 16));
            ++cursor;
            return only_white_space_remains(cursor);
        }
        if (bit_count != 18u) {
            return false;
        }
        accumulator <<= bits_per_character;
        bytes.push_back(static_cast<std::uint8_t>(accumulator >> 16));
        bytes.push_back(static_cast<std::uint8_t>(accumulator >> 8));
        return only_white_space_remains(cursor);
    }
}

void encode_base64(std::uint8_t const* data, std::size_t size, std::string& text) {
    text.clear();
    std::uint32_t column = 0;
    std::size_t offset = 0;
    for (std::size_t group = size / 3; group != 0; --group, offset += 3) {
        std::uint32_t const first = data[offset];
        std::uint32_t const second = data[offset + 1];
        std::uint32_t const third = data[offset + 2];
        push_encoded(text, column, ALPHABET[first >> 2]);
        push_encoded(text, column, ALPHABET[((first << 16 | second << 8) >> 12) & 0x3f]);
        push_encoded(text, column, ALPHABET[((second << 8 | third) >> 6) & 0x3f]);
        push_encoded(text, column, ALPHABET[third & 0x3f]);
    }
    auto const remainder = size - size / 3 * 3;
    if (remainder == 1) {
        std::uint32_t const first = data[offset];
        push_encoded(text, column, ALPHABET[first >> 2]);
        push_encoded(text, column, ALPHABET[(first << 4) & 0x30]);
        push_encoded(text, column, PADDING_CHARACTER);
        push_encoded(text, column, PADDING_CHARACTER);
        return;
    }
    if (remainder == 2) {
        std::uint32_t const first = data[offset];
        std::uint32_t const second = data[offset + 1];
        push_encoded(text, column, ALPHABET[first >> 2]);
        push_encoded(text, column, ALPHABET[((first << 16 | second << 8) >> 12) & 0x3f]);
        push_encoded(text, column, ALPHABET[(second << 2) & 0x3c]);
        push_encoded(text, column, PADDING_CHARACTER);
    }
}

}
