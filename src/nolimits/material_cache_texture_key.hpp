#pragma once

#include "engine/file_path.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct MaterialCacheTextureKey {
    std::array<engine::FilePath, 0x5> textures;
    std::uint16_t flags = 0;
    float parameter = 0;
    std::int32_t color = 0;
    std::uint8_t surface_type = 0;
    bool uses_color_map = false;

    bool matches(std::uint8_t requested_surface_type, bool requested_uses_color_map, std::uint32_t requested_color, char const* first_texture,
                 char const* second_texture, char const* third_texture, char const* fourth_texture, char const* fifth_texture, std::uint16_t requested_flags,
                 float requested_parameter) const;
};
}
