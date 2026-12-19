#include "nolimits/ride_control.hpp"

#include "engine/wide_text.hpp"
#include "nolimits/coaster.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
namespace {
constexpr std::uint32_t SPACE_CHARACTER = 0x20;

bool keeps_label_character(std::uint32_t character) {
    if ('0' <= character && character <= '9') {
        return true;
    }
    if (((character & 0xffffffdf) - 0x41) < 0x1a) {
        return true;
    }
    return character == SPACE_CHARACTER || character == 0x2e;
}
}

void sanitize_ride_control_label(std::string& label) {
    std::wstring wide;
    engine::assign_wide_from_utf8(wide, label.c_str());
    auto position = wide.size();
    while (position != 0) {
        --position;
        auto const character = static_cast<std::uint32_t>(wide[position]);
        if (!keeps_label_character(character)) {
            wide[position] = static_cast<wchar_t>(SPACE_CHARACTER);
        }
    }
    label = engine::utf8_from_wide(wide);
}
}
