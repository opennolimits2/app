#include "engine/string_tools.hpp"

#include "engine/locale_scope.hpp"
#include "engine/unicode.hpp"
#include "engine/unicode_character.hpp"
#include "engine/utf8_decoder.hpp"

#include <algorithm>
#include <cctype>
#include <clocale>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#if __has_include(<cxxabi.h>)
#include <cxxabi.h>
#endif

namespace engine {

std::string demangle(char const* name) {
    std::string text;
#if __has_include(<cxxabi.h>)
    std::int32_t status;
    auto* const demangled = abi::__cxa_demangle(name, nullptr, nullptr, &status);
    if (demangled == nullptr) {
        text.assign(name);
        return text;
    }
    text.assign(demangled);
    std::free(demangled);
#else
    text.assign(name);
#endif
    return text;
}

bool starts_with(char const* text, char const* prefix) {
    while (*prefix != 0) {
        if (*text++ != *prefix++) {
            return false;
        }
    }
    return true;
}

bool starts_with_wide(wchar_t const* text, wchar_t const* prefix) {
    while (*prefix != 0) {
        if (*text++ != *prefix++) {
            return false;
        }
    }
    return true;
}

bool ends_with(std::string const& text, char const* suffix) {
    auto size = text.size();
    auto suffix_size = std::strlen(suffix);
    if (size < suffix_size) {
        return false;
    }
    return std::strcmp(text.data() + (size - suffix_size), suffix) == 0;
}

std::int32_t compare_unicode_with_ascii(std::uint32_t const* text, char const* ascii) {
    while (true) {
        auto const character = *text++;
        auto const ascii_character = static_cast<std::uint8_t>(*ascii++);
        if (character == 0) {
            return ascii_character != 0 ? -1 : 0;
        }
        if (ascii_character == 0) {
            return 1;
        }
        if (character < ascii_character) {
            return -1;
        }
        if (character > ascii_character) {
            return 1;
        }
    }
}

std::int32_t compare_case_insensitive(char const* left, char const* right) {
    while (true) {
        int left_character = static_cast<signed char>(*left++);
        int right_character = static_cast<signed char>(*right++);
        if (left_character == 0) {
            return right_character != 0 ? -1 : 0;
        }
        if (right_character == 0) {
            return 1;
        }
        if (std::isupper(left_character)) {
            left_character = std::tolower(left_character);
        }
        if (std::isupper(right_character)) {
            right_character = std::tolower(right_character);
        }
        if (static_cast<signed char>(left_character) < static_cast<signed char>(right_character)) {
            return -1;
        }
        if (static_cast<signed char>(left_character) > static_cast<signed char>(right_character)) {
            return 1;
        }
    }
}

std::int32_t compare_case_insensitive_utf8(char const* left, char const* right) {
    Utf8Decoder left_decoder{.cursor = left};
    Utf8Decoder right_decoder{.cursor = right};
    while (true) {
        UnicodeCharacter left_character{.value = left_decoder.next()};
        UnicodeCharacter right_character{.value = right_decoder.next()};
        if (left_character.value == 0 || right_character.value == 0) {
            if (left_character.value == right_character.value) {
                return 0;
            }
            return left_character.value != 0 ? 1 : -1;
        }
        if (left_character.is_upper()) {
            left_character.value = left_character.to_lower();
        }
        if (right_character.is_upper()) {
            right_character.value = right_character.to_lower();
        }
        if (left_character.value > right_character.value) {
            return 1;
        }
        if (left_character.value != right_character.value) {
            return -1;
        }
    }
}

void replace_all(char const* search, char const* replacement, std::string& text) {
    auto search_length = std::strlen(search);
    if (search_length == 0) {
        return;
    }
    auto replacement_length = std::strlen(replacement);
    std::size_t position = 0;
    do {
        position = text.find(search, position, search_length);
        if (position == std::string::npos) {
            return;
        }
        text.replace(position, search_length, replacement);
        position += replacement_length;
    } while (position + search_length <= text.size());
}

void ensure_trailing_newline(std::string& text, bool when_empty) {
    if (text.empty()) {
        if (when_empty) {
            text.push_back('\n');
        }
        return;
    }
    if (text.back() != '\n') {
        text.push_back('\n');
    }
}

bool is_blank(char const* text) {
    if (text == nullptr) {
        return true;
    }
    unsigned char character = 0;
    do {
        character = static_cast<unsigned char>(*text++);
    } while (character != 0 && character < 0x21);
    return character == 0;
}

void trim(std::string& text) {
    while (!text.empty() && static_cast<unsigned char>(text.back()) <= ' ') {
        text.erase(text.size() - 1, 1);
    }
    while (!text.empty() && static_cast<unsigned char>(text.front()) <= ' ') {
        text.erase(0, 1);
    }
}

void trim_wide(std::wstring& text) {
    auto const is_content = [](wchar_t character) { return static_cast<std::uint32_t>(character) > 0x20; };
    auto const last_content = std::find_if(text.rbegin(), text.rend(), is_content);
    text.erase(text.size() - static_cast<std::size_t>(last_content - text.rbegin()));
    auto const first_content = std::find_if(text.begin(), text.end(), is_content);
    text.erase(0, static_cast<std::size_t>(first_content - text.begin()));
}

std::string trimmed(std::string const& text) {
    auto result = text;
    trim(result);
    return result;
}

bool is_identifier_character(char character, bool is_first) {
    auto code = static_cast<unsigned char>(character);
    if (static_cast<unsigned>(code - 'a') < 26u || code == '_' || static_cast<unsigned>(code - 'A') < 26u) {
        return true;
    }
    return character > '/' && character < ':' && !is_first;
}

bool is_identifier(char const* text) {
    auto first = static_cast<unsigned char>(text[0]);
    if (first == 0) {
        return false;
    }
    if (static_cast<unsigned>(first - 'a') >= 26u && first != '_' && static_cast<unsigned>(first - 'A') > 25u) {
        return false;
    }
    for (auto const* cursor = text + 1; *cursor != 0; ++cursor) {
        auto code = static_cast<unsigned char>(*cursor);
        if (static_cast<unsigned>(code - 'a') < 26u || static_cast<unsigned>(code - '0') < 10u || code == '_' ||
            static_cast<unsigned>(code - 'A') <= 25u) {
            continue;
        }
        return false;
    }
    return true;
}

bool is_integer(char const* text) {
    if (text == nullptr) {
        return false;
    }
    auto first = static_cast<signed char>(text[0]);
    if (first == 0) {
        return false;
    }
    if (static_cast<unsigned>(first - '0') >= 10u && first != '-' && first != '+') {
        return false;
    }
    for (auto const* cursor = text + 1; *cursor != 0; ++cursor) {
        if (static_cast<unsigned>(static_cast<signed char>(*cursor) - '0') > 9u) {
            return false;
        }
    }
    return true;
}

std::int32_t to_int32(char const* text) {
    char* end = nullptr;
    std::int64_t value = std::strtoll(text, &end, 10);
    auto lower_clamped = value > std::numeric_limits<std::int32_t>::min() ? value : std::numeric_limits<std::int32_t>::min();
    auto clamped = value > std::numeric_limits<std::int32_t>::max() ? std::numeric_limits<std::int32_t>::max()
                                                                     : static_cast<std::int32_t>(lower_clamped);
    return end == text ? 0 : clamped;
}

double to_double(char const* text, bool* failed) {
    double value = 0;
    if (std::sscanf(text, "%lf", &value) != 1) {
        value = 0;
        if (failed != nullptr) {
            *failed = true;
        }
        return value;
    }
    if (failed != nullptr) {
        *failed = false;
    }
    return value;
}

double to_classic_double(char const* text) {
    ClassicLocaleScope const scope;
    double value = 0;
    if (std::sscanf(text, "%lf", &value) != 1) {
        value = 0;
    }
    return value;
}

void FreeText::operator()(char* text) const {
    std::free(text);
}

char* copy_bounded(char* destination, char const* source, std::int32_t capacity) {
    auto* result = std::strncpy(destination, source, static_cast<std::size_t>(static_cast<std::int64_t>(capacity - 1)));
    result[static_cast<std::int64_t>(capacity) - 1] = 0;
    return result;
}

void to_lower(std::string& text) {
    Utf8Decoder scan{.cursor = text.c_str()};
    auto needs_lowering = false;
    while (scan.cursor != nullptr && *scan.cursor != 0) {
        UnicodeCharacter const character{.value = scan.next()};
        if (character.is_upper()) {
            needs_lowering = true;
            break;
        }
    }
    if (!needs_lowering) {
        return;
    }
    std::vector<std::uint32_t> characters;
    characters.reserve(text.size());
    Utf8Decoder decoder{.cursor = text.c_str()};
    while (decoder.cursor != nullptr && *decoder.cursor != 0) {
        UnicodeCharacter character{.value = decoder.next()};
        if (character.is_upper()) {
            character.value = character.to_lower();
        }
        characters.push_back(character.value);
    }
    unicode_to_utf8(characters, text);
}

bool string_equals(std::string const& text, char const* other) {
    auto const length = std::strlen(other);
    if (text.size() != length) {
        return false;
    }
    return text.compare(0, std::string::npos, other, length) == 0;
}

char locale_decimal_point() {
    std::string saved_locale;
    auto const* current = std::setlocale(LC_ALL, nullptr);
    if (std::strcmp(current, "C") == 0) {
        saved_locale.assign(current);
        apply_classic_locale();
    }
    auto const* conventions = std::localeconv();
    auto point = '.';
    if (conventions->decimal_point != nullptr && *conventions->decimal_point != 0) {
        point = *conventions->decimal_point;
    }
    if (!saved_locale.empty()) {
        std::setlocale(LC_ALL, saved_locale.c_str());
    }
    return point;
}

}
