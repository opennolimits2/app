#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace nolimits {
struct VersionNumber {
    std::uint8_t major_version = 0;
    std::uint8_t minor_version = 0;
    std::uint8_t revision = 0;
    std::uint8_t build = 0;

    std::string text() const;
    bool is_newer_than(VersionNumber const& other) const;
    bool parse(char const* text);
    bool parse_four_components(char const* text);
    bool parse_two_components(char const* text);
};
}
