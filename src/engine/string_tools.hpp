#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace engine {
struct FreeText {
    void operator()(char* text) const;
};

using HeapText = std::unique_ptr<char, FreeText>;

bool starts_with(char const* text, char const* prefix);
std::string demangle(char const* name);
bool starts_with_wide(wchar_t const* text, wchar_t const* prefix);
bool ends_with(std::string const& text, char const* suffix);
std::int32_t compare_case_insensitive(char const* left, char const* right);
std::int32_t compare_case_insensitive_utf8(char const* left, char const* right);
std::int32_t compare_unicode_with_ascii(std::uint32_t const* text, char const* ascii);
void replace_all(char const* search, char const* replacement, std::string& text);
void ensure_trailing_newline(std::string& text, bool when_empty);
bool is_blank(char const* text);
void trim(std::string& text);
void trim_wide(std::wstring& text);
void to_lower(std::string& text);
std::string trimmed(std::string const& text);
bool is_identifier_character(char character, bool is_first);
bool is_identifier(char const* text);
bool is_integer(char const* text);
std::int32_t to_int32(char const* text);
double to_double(char const* text, bool* failed);
double to_classic_double(char const* text);
char* copy_bounded(char* destination, char const* source, std::int32_t capacity);
char locale_decimal_point();
void apply_classic_locale();
bool string_equals(std::string const& text, char const* other);

inline bool is_true(std::string const& value) {
    return compare_case_insensitive_utf8(value.c_str(), "true") == 0;
}

inline bool is_white_space(std::uint32_t character) {
    return character == ' ' || character == '\t' || character == '\n' || character == '\r';
}

inline bool is_letter_or_latin1(std::uint32_t character) {
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') || (character >= 0xc0 && character <= 0xd6) ||
           (character >= 0xd8 && character <= 0xf6) || (character >= 0xf8 && character <= 0xff);
}

inline bool is_name_start(std::uint32_t character) {
    return is_letter_or_latin1(character) || character == '_';
}

inline bool fail_with(std::string* reason, char const* text) {
    if (reason != nullptr) {
        reason->assign(text);
    }
    return false;
}

}
