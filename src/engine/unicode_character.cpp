#include "engine/unicode_character.hpp"

#include "engine/error_object.hpp"
#include "engine/xml.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cwctype>
#include <string>
#include <vector>

namespace engine {
bool UnicodeCharacter::is_lower() const {
    return std::iswlower(static_cast<wint_t>(value)) != 0;
}

bool UnicodeCharacter::is_upper() const {
    return std::iswupper(static_cast<wint_t>(value)) != 0;
}

std::uint32_t UnicodeCharacter::to_lower() const {
    return static_cast<std::uint32_t>(std::towlower(static_cast<wint_t>(value)));
}

std::uint32_t UnicodeCharacter::to_upper() const {
    return static_cast<std::uint32_t>(std::towupper(static_cast<wint_t>(value)));
}

void UnicodeCharacter::append_utf8(std::string& text) const {
    std::array<char, 4> bytes{};
    std::size_t count = 0;
    if (value <= 0x7f) {
        bytes[0] = static_cast<char>(value);
        count = 1;
    } else if (value <= 0x7ff) {
        bytes[0] = static_cast<char>((value >> 6) - 0x40);
        bytes[1] = static_cast<char>(0x80 | (value & 0x3f));
        count = 2;
    } else if ((value >> 16) == 0) {
        bytes[0] = static_cast<char>((value >> 12) - 0x20);
        bytes[1] = static_cast<char>(0x80 | ((value >> 6) & 0x3f));
        bytes[2] = static_cast<char>(0x80 | (value & 0x3f));
        count = 3;
    } else if ((value >> 16) <= 0x10) {
        bytes[0] = static_cast<char>((value >> 18) - 0x10);
        bytes[1] = static_cast<char>(0x80 | ((value >> 12) & 0x3f));
        bytes[2] = static_cast<char>(0x80 | ((value >> 6) & 0x3f));
        bytes[3] = static_cast<char>(0x80 | (value & 0x3f));
        count = 4;
    } else {
        text.push_back('?');
        return;
    }
    text.append(bytes.data(), count);
}

void UnicodeCharacter::append_utf8_characters(std::vector<char>& characters) const {
    auto const value = this->value;
    std::array<char, 4> bytes{};
    std::size_t count = 0;
    if (value <= 0x7f) {
        bytes[0] = static_cast<char>(value);
        count = 1;
    } else if (value <= 0x7ff) {
        bytes[0] = static_cast<char>((value >> 6) - 0x40);
        bytes[1] = static_cast<char>(0x80 | (value & 0x3f));
        count = 2;
    } else if ((value >> 16) == 0) {
        bytes[0] = static_cast<char>((value >> 12) - 0x20);
        bytes[1] = static_cast<char>(0x80 | ((value >> 6) & 0x3f));
        bytes[2] = static_cast<char>(0x80 | (value & 0x3f));
        count = 3;
    } else if ((value >> 16) <= 0x10) {
        bytes[0] = static_cast<char>((value >> 18) - 0x10);
        bytes[1] = static_cast<char>(0x80 | ((value >> 12) & 0x3f));
        bytes[2] = static_cast<char>(0x80 | ((value >> 6) & 0x3f));
        bytes[3] = static_cast<char>(0x80 | (value & 0x3f));
        count = 4;
    } else {
        characters.push_back('?');
        return;
    }
    for (std::size_t index = 0; index < count; ++index) {
        characters.push_back(bytes[index]);
    }
}

void UnicodeCharacter::append_xml_character(std::vector<char>& characters) const {
    if (value > 0x7f) {
        append_utf8_characters(characters);
        return;
    }
    characters.push_back(static_cast<char>(value));
}
}
