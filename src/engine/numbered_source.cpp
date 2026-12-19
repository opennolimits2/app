#include "engine/numbered_source.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace engine {
namespace {
constexpr char PRINTABLE_CHARACTER = 0x21;
constexpr std::size_t LINE_PREFIX_SIZE = 0x64;
}

void append_numbered_line(std::string& output, bool skip_blank, std::string const& line, std::int32_t number, std::int32_t offset, bool omit_offset) {
    if (skip_blank) {
        auto const printable = std::any_of(line.begin(), line.end(), [](char character) {
            return static_cast<unsigned char>(character) >= static_cast<unsigned char>(PRINTABLE_CHARACTER);
        });
        if (!printable) {
            return;
        }
    }
    if (!output.empty()) {
        output.push_back('\n');
    }
    std::array<char, LINE_PREFIX_SIZE> prefix{};
    if (omit_offset) {
        std::snprintf(prefix.data(), prefix.size(), "%04d: ", number);
    } else {
        std::snprintf(prefix.data(), prefix.size(), "%04d (%06d): ", number, offset);
    }
    output.append(prefix.data());
    output.append(line.data(), line.size());
}

std::string numbered_source(char const* text, ListingOption const* listing_options) {
    std::string result;
    auto const options = *listing_options;
    std::string line;
    if (text[0] == 0) {
        return result;
    }
    auto const skip_blank = has_flag(options, ListingOption::skip_blank);
    auto const omit_offset = has_flag(options, ListingOption::omit_offset);
    std::int32_t number = 1;
    std::size_t index = 0;
    std::size_t next = 0;
    auto character = text[0];
    do {
        next = index + 1;
        if (character == '\n') {
            append_numbered_line(result, skip_blank, line, number, static_cast<std::int32_t>(next), omit_offset);
            line.clear();
            ++number;
        } else if (character != '\r') {
            line.push_back(character);
        }
        character = text[next];
        index = next;
    } while (character != 0);
    if (!line.empty()) {
        append_numbered_line(result, skip_blank, line, number, static_cast<std::int32_t>(next), omit_offset);
    }
    return result;
}

}
