#pragma once

#include "engine/file_path.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace engine {
struct Texture;
}

namespace nolimits {
struct MaterialTexturePath;

struct MaterialCacheColorKey {
    std::uint32_t color = 0;
    std::uint16_t flags = 0;
    std::uint8_t wear_index = 0;
};
}
