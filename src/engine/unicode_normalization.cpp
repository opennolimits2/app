#include "engine/unicode_normalization.hpp"

#include "engine/unicode.hpp"
#include "engine/unicode_normalization_tables.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine {

namespace {

constexpr std::uint32_t hangul_syllable_base = 0xac00;
constexpr std::uint32_t hangul_leading_base = 0x1100;
constexpr std::uint32_t hangul_vowel_base = 0x1161;
constexpr std::uint32_t hangul_trailing_base = 0x11a7;
constexpr std::uint32_t hangul_leading_count = 19;
constexpr std::uint32_t hangul_vowel_count = 21;
constexpr std::uint32_t hangul_trailing_count = 28;
constexpr std::uint32_t hangul_vowel_trailing_count = hangul_vowel_count * hangul_trailing_count;
constexpr std::uint32_t hangul_syllable_count = hangul_leading_count * hangul_vowel_trailing_count;
constexpr std::uint32_t NOT_COMBINING = 0;
constexpr std::uint32_t blocked_combining_class = 256;

std::uint32_t find_combining_class(std::uint32_t code_point) {
    auto const range = std::upper_bound(combining_class_ranges.begin(), combining_class_ranges.end(), code_point,
                                        [](std::uint32_t value, CombiningClassRange const& entry) { return value < entry.first; });
    if (range == combining_class_ranges.begin()) {
        return NOT_COMBINING;
    }
    auto const& candidate = *(range - 1);
    return code_point <= candidate.last ? candidate.combining_class : NOT_COMBINING;
}

void append_decomposition(std::uint32_t code_point, std::vector<std::uint32_t>& characters) {
    if (code_point >= hangul_syllable_base && code_point < hangul_syllable_base + hangul_syllable_count) {
        auto const index = code_point - hangul_syllable_base;
        characters.push_back(hangul_leading_base + index / hangul_vowel_trailing_count);
        characters.push_back(hangul_vowel_base + index % hangul_vowel_trailing_count / hangul_trailing_count);
        if (auto const trailing = index % hangul_trailing_count; trailing != 0) {
            characters.push_back(hangul_trailing_base + trailing);
        }
        return;
    }
    auto const entry = std::lower_bound(canonical_decompositions.begin(), canonical_decompositions.end(), code_point,
                                        [](CanonicalDecomposition const& candidate, std::uint32_t value) { return candidate.code_point < value; });
    if (entry == canonical_decompositions.end() || entry->code_point != code_point) {
        characters.push_back(code_point);
        return;
    }
    append_decomposition(entry->first, characters);
    if (entry->second != 0) {
        append_decomposition(entry->second, characters);
    }
}

void order_canonically(std::vector<std::uint32_t>& characters) {
    for (std::size_t index = 1; index < characters.size(); ++index) {
        auto const combining_class = find_combining_class(characters[index]);
        if (combining_class == NOT_COMBINING) {
            continue;
        }
        for (auto position = index; position > 0 && find_combining_class(characters[position - 1]) > combining_class; --position) {
            std::swap(characters[position - 1], characters[position]);
        }
    }
}

std::uint32_t composed_code_point(std::uint32_t first, std::uint32_t second) {
    if (first >= hangul_leading_base && first < hangul_leading_base + hangul_leading_count && second >= hangul_vowel_base &&
        second < hangul_vowel_base + hangul_vowel_count) {
        return hangul_syllable_base + ((first - hangul_leading_base) * hangul_vowel_count + second - hangul_vowel_base) * hangul_trailing_count;
    }
    if (first >= hangul_syllable_base && first < hangul_syllable_base + hangul_syllable_count &&
        (first - hangul_syllable_base) % hangul_trailing_count == 0 && second > hangul_trailing_base &&
        second < hangul_trailing_base + hangul_trailing_count) {
        return first + second - hangul_trailing_base;
    }
    auto const entry = std::lower_bound(canonical_compositions.begin(), canonical_compositions.end(), std::pair(first, second),
                                        [](CanonicalComposition const& candidate, std::pair<std::uint32_t, std::uint32_t> const& value) {
                                            return std::pair(candidate.first, candidate.second) < value;
                                        });
    if (entry == canonical_compositions.end() || entry->first != first || entry->second != second) {
        return 0;
    }
    return entry->composite;
}

void compose_canonically(std::vector<std::uint32_t>& characters) {
    if (characters.empty()) {
        return;
    }
    std::size_t starter_position = 0;
    auto last_combining_class = find_combining_class(characters[0]) == NOT_COMBINING ? NOT_COMBINING : blocked_combining_class;
    std::size_t composed_size = 1;
    for (std::size_t index = 1; index < characters.size(); ++index) {
        auto const character = characters[index];
        auto const combining_class = find_combining_class(character);
        auto const composite = composed_code_point(characters[starter_position], character);
        if (composite != 0 && (last_combining_class < combining_class || last_combining_class == NOT_COMBINING)) {
            characters[starter_position] = composite;
            continue;
        }
        if (combining_class == NOT_COMBINING) {
            starter_position = composed_size;
        }
        last_combining_class = combining_class;
        characters[composed_size++] = character;
    }
    characters.resize(composed_size);
}

}

std::string normalized_nfc(std::string_view text) {
    std::string result(text);
    if (is_ascii(result.c_str()) || !is_valid_utf8(result.c_str())) {
        return result;
    }
    std::vector<std::uint32_t> characters;
    if (!utf8_to_unicode(result.c_str(), characters)) {
        return result;
    }
    std::vector<std::uint32_t> decomposed;
    decomposed.reserve(characters.size());
    for (auto const character : characters) {
        append_decomposition(character, decomposed);
    }
    order_canonically(decomposed);
    compose_canonically(decomposed);
    std::string composed;
    if (!unicode_to_utf8(decomposed, composed)) {
        return result;
    }
    return composed;
}

}
