#pragma once

#include <cstdint>

namespace engine::lightwave {

constexpr std::uint32_t chunk_id(char const (&text)[5]) {
    return (static_cast<std::uint32_t>(static_cast<std::uint8_t>(text[0])) << 24) |
           (static_cast<std::uint32_t>(static_cast<std::uint8_t>(text[1])) << 16) |
           (static_cast<std::uint32_t>(static_cast<std::uint8_t>(text[2])) << 8) | static_cast<std::uint32_t>(static_cast<std::uint8_t>(text[3]));
}

}
