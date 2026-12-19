#include "engine/temp_c_string.hpp"

#include "engine/unicode_character.hpp"
#include "engine/utf8_decoder.hpp"
#include "engine/unicode.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace engine {
template <std::size_t inline_capacity>
TempCString<inline_capacity>::TempCString() {
    memory.inline_storage[0] = std::byte{0};
}

template <std::size_t inline_capacity>
void TempCString<inline_capacity>::clear() {
    length = 0;
    *text = 0;
}

template <std::size_t inline_capacity>
void TempCString<inline_capacity>::append(char const* suffix) {
    auto const suffix_length = std::strlen(suffix);
    auto const preserved = length;
    text = reinterpret_cast<char*>(memory.reserve(suffix_length + 1 + preserved, preserved));
    std::memcpy(text + length, suffix, suffix_length + 1);
    length = length + suffix_length;
}

template <std::size_t inline_capacity>
char const* TempCString<inline_capacity>::c_str() const {
    return text;
}

template <bool (UnicodeCharacter::*converts)() const, std::uint32_t (UnicodeCharacter::*conversion)() const>
void VStringC::convert_case() {
    auto const* const text = c_str();
    Utf8Decoder decoder = {.cursor = text, .invalid = false};
    std::vector<std::uint32_t> characters;
    auto const length = get_length();
    characters.reserve(length);
    if (text == nullptr) {
        return;
    }
    auto changed = false;
    while (decoder.cursor != nullptr && *decoder.cursor != 0) {
        UnicodeCharacter character = {.value = decoder.next()};
        if ((character.*converts)()) {
            character.value = (character.*conversion)();
            changed = true;
        }
        characters.push_back(character.value);
    }
    if (!changed) {
        return;
    }
    std::string converted;
    unicode_to_utf8(characters, converted);
    clear();
    append(converted.c_str());
}

template <std::size_t inline_capacity>
void TempCString<inline_capacity>::assign(std::string const& source) {
    clear();
    append(source.c_str());
}

template <std::size_t inline_capacity>
std::size_t TempCString<inline_capacity>::get_length() const {
    return length;
}

template <std::size_t inline_capacity>
bool TempCString<inline_capacity>::is_empty() const {
    return length == 0;
}

template <std::size_t inline_capacity>
void TempCString<inline_capacity>::append_character(char character) {
    auto const preserved = length;
    text = reinterpret_cast<char*>(memory.reserve(preserved + 2, preserved));
    text[preserved] = character;
    auto* const current_text = text;
    auto const current_length = length;
    length = current_length + 1;
    current_text[current_length + 1] = 0;
}

void VStringC::append_string(std::string const& suffix) {
    append(suffix.c_str());
}

void VStringC::append_text(VStringC const* other) {
    append(other->c_str());
}

void VStringC::to_lower() {
    convert_case<&UnicodeCharacter::is_upper, &UnicodeCharacter::to_lower>();
}

void VStringC::to_upper() {
    convert_case<&UnicodeCharacter::is_lower, &UnicodeCharacter::to_upper>();
}

template struct TempCString<128>;
}
