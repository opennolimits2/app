#pragma once

#include "engine/file.hpp"

#include <cstdint>

namespace engine {
namespace GIF {
struct DictionaryEntry {
    std::int32_t prefix = -1;
    std::uint8_t suffix = 0;

    static std::int32_t root_code(DictionaryEntry const* dictionary, std::int32_t code);
};
}
}
