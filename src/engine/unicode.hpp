#pragma once

#include "engine/temp_memory.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
bool is_ascii(char const* text);
bool is_valid_utf8(char const* text);
char to_latin1(std::uint32_t code_point);
std::uint32_t decode_utf8(char const* bytes, std::int32_t count, std::int32_t* consumed, std::int32_t* required);
std::uint32_t latin1_to_unicode(char character);
std::uint32_t windows_1252_to_unicode(std::int32_t character);
std::uint32_t mac_roman_to_unicode(std::uint8_t character);
void windows_1252_to_utf8(char const* text, std::string& converted);
bool utf8_to_unicode(char const* text, std::vector<std::uint32_t>& characters);
bool unicode_to_latin1(std::vector<std::uint32_t> const& characters, std::string& text, bool reserve);
bool unicode_to_utf8(std::vector<std::uint32_t> const& characters, std::string& text);
}
