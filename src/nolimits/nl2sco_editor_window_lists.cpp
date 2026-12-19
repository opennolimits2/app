#include "nolimits/nl2sco_editor_window.hpp"

#include "engine/file_path.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string>

namespace nolimits {

std::string generate_unique_identifier() {
    std::random_device device;
    std::uniform_int_distribution<std::uint32_t> distribution;
    std::array<std::uint32_t, 4> words{};
    for (auto& word : words) {
        word = distribution(device);
    }
    words[1] = (words[1] & 0xffff0fff) | 0x00004000;
    words[2] = (words[2] & 0x3fffffff) | 0x80000000;
    constexpr auto DIGITS = "0123456789abcdef";
    std::string identifier;
    for (std::size_t nibble = 0; nibble != 32; ++nibble) {
        if (nibble == 8 || nibble == 12 || nibble == 16 || nibble == 20) {
            identifier.push_back('-');
        }
        identifier.push_back(DIGITS[(words[nibble / 8] >> (28 - 4 * (nibble % 8))) & 0xf]);
    }
    return identifier;
}

}
