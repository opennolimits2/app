#include "engine/wildcard.hpp"

#include "engine/unicode_character.hpp"
#include "engine/utf8_decoder.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace engine {

namespace {

constexpr std::uint32_t ANY_SEQUENCE = '*';

std::uint32_t folded(std::uint32_t code_point, bool case_insensitive) {
    UnicodeCharacter const character = {.value = code_point};
    if (!case_insensitive || !character.is_upper()) {
        return code_point;
    }
    return character.to_lower();
}

bool find_sequence_before(std::vector<std::uint32_t> const& pattern, std::size_t& index) {
    while (index != 0) {
        --index;
        if (pattern[index] == ANY_SEQUENCE) {
            return true;
        }
    }
    return false;
}

}

bool wildcard_match(char const* text, char const* pattern, bool case_insensitive) {
    std::vector<std::uint32_t> text_points;
    std::vector<std::uint32_t> pattern_points;
    auto const text_empty = text == nullptr || text[0] == 0;
    if (pattern == nullptr || pattern[0] == 0) {
        return text_empty;
    }
    auto const decode_points = [](char const* encoded, std::vector<std::uint32_t>& code_points) {
        code_points.clear();
        Utf8Decoder decoder = {.cursor = encoded};
        for (auto code_point = decoder.next(); code_point != 0; code_point = decoder.next()) {
            code_points.push_back(code_point);
        }
    };
    if (text != nullptr) {
        decode_points(text, text_points);
    }
    decode_points(pattern, pattern_points);
    auto const text_count = text_points.size();
    auto const pattern_count = pattern_points.size();
    std::size_t limit = 0;
    std::size_t index = 0;
    auto first_match = SIZE_MAX;
    auto previous_match = SIZE_MAX;
    while (true) {
        if (index >= pattern_count) {
            if (limit == text_count || first_match == SIZE_MAX) {
                return limit == text_count;
            }
            if (!find_sequence_before(pattern_points, index)) {
                return false;
            }
            previous_match = first_match;
            continue;
        }
        auto const expected = folded(pattern_points[index], case_insensitive);
        if (expected == ANY_SEQUENCE) {
            first_match = SIZE_MAX;
            limit = text_count;
            ++index;
            continue;
        }
        limit = std::min(limit + 1, text_count);
        auto found = SIZE_MAX;
        for (auto position = previous_match + 1; position < limit; ++position) {
            if (expected == '?' || expected == folded(text_points[position], case_insensitive)) {
                found = position;
                break;
            }
        }
        if (found == SIZE_MAX) {
            if (first_match == SIZE_MAX || !find_sequence_before(pattern_points, index)) {
                return false;
            }
            previous_match = first_match;
            continue;
        }
        limit = found + 1;
        if (first_match == SIZE_MAX) {
            first_match = found;
        }
        previous_match = found;
        ++index;
    }
}

}
