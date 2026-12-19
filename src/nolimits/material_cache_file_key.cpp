#include "nolimits/material_cache_file_key.hpp"

#include "engine/file_path.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/material_cache.hpp"
#include "nolimits/material_texture_path.hpp"
#include "nolimits/paths.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
bool MaterialCacheFileKey::matches(MaterialTexturePath const& texture, std::uint16_t requested_flags, std::shared_ptr<engine::Texture> const& requested_fallback) const {
    if (flags != requested_flags) {
        return false;
    }
    if (texture_group != texture.texture_group) {
        return false;
    }
    if (path.text != texture.path.text) {
        return false;
    }
    if (color != texture.color) {
        return false;
    }
    if (adjusted_color != texture.adjusted_color) {
        return false;
    }
    if (surface_type != texture.surface_type) {
        return false;
    }
    if (wear_index != texture.wear_index) {
        return false;
    }
    return fallback == requested_fallback;
}
}
