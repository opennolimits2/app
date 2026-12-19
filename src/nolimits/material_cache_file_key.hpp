#pragma once

#include "engine/file_path.hpp"

#include <cstdint>
#include <memory>

namespace engine {
struct Texture;
}

namespace nolimits {
struct MaterialTexturePath;

struct MaterialCacheFileKey {
    engine::FilePath path;
    std::uint32_t color = 0xffffffff;
    std::uint32_t adjusted_color = 0xffffffff;
    std::uint8_t surface_type = 0;
    std::uint8_t wear_index = 0;
    std::uint8_t texture_group = 0;
    std::uint16_t flags = 0;
    std::shared_ptr<engine::Texture> fallback;

    bool matches(MaterialTexturePath const& texture, std::uint16_t requested_flags, std::shared_ptr<engine::Texture> const& requested_fallback) const;
};
}
