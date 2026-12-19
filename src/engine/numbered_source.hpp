#pragma once

#include "engine/flags.hpp"

#include <cstdint>
#include <string>

namespace engine {
enum class ListingOption : std::uint32_t {
    skip_blank = 0x1,
    omit_offset = 0x2,
};
}

template <>
inline constexpr bool is_flag_enum<engine::ListingOption> = true;

namespace engine {
std::string numbered_source(char const* text, ListingOption const* options);
void append_numbered_line(std::string& output, bool skip_blank, std::string const& line, std::int32_t number, std::int32_t offset, bool omit_offset);
}
