#pragma once

#include "engine/temp_memory.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct UnicodeCharacter {
    std::uint32_t value = 0;

    bool is_lower() const;
    bool is_upper() const;
    std::uint32_t to_lower() const;
    std::uint32_t to_upper() const;
    void append_utf8(std::string& text) const;
    void append_utf8_characters(std::vector<char>& characters) const;
    void append_xml_character(std::vector<char>& characters) const;
};
}
