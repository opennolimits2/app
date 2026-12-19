#include "nolimits/material_cache_texture_key.hpp"

#include "engine/file_path.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/material_cache.hpp"
#include "nolimits/paths.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
bool MaterialCacheTextureKey::matches(std::uint8_t requested_surface_type, bool requested_uses_color_map, std::uint32_t requested_color,
                                      char const* first_texture, char const* second_texture, char const* third_texture, char const* fourth_texture,
                                      char const* fifth_texture, std::uint16_t requested_flags, float requested_parameter) const {
    if (surface_type != requested_surface_type || uses_color_map != requested_uses_color_map || parameter != requested_parameter ||
        flags != requested_flags) {
        return false;
    }
    if (!textures[0].equals_text(first_texture)) {
        return false;
    }
    if (requested_uses_color_map) {
        if (color != static_cast<std::int32_t>(requested_color) || !textures[1].equals_text(second_texture)) {
            return false;
        }
    }
    return textures[2].equals_text(third_texture) && textures[3].equals_text(fourth_texture) && textures[4].equals_text(fifth_texture);
}
}
