#include "engine/texture.hpp"

#include "engine/graph_tools_bitmap.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/texture_extra_data.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <utility>

namespace engine {
std::uint32_t Texture::has_stencil() const {
    return format == PixelFormat::depth24_stencil8 ? 8 : 0;
}

namespace {
std::int64_t mipmapped_byte_size(BitmapSize size, PixelFormat format, std::uint8_t msaa) {
    auto width = size.width;
    auto height = size.height;
    if (width <= 0 && height < 1) {
        return 0;
    }
    std::int64_t bytes = 0;
    while (true) {
        bytes += texture_byte_size(std::max(width, 1), std::max(height, 1), format, msaa);
        auto const continues = width > 1 || height > 1;
        width >>= 1;
        height >>= 1;
        if (!continues) {
            return bytes;
        }
    }
}
}

void Texture::discard() {
}

void* Texture::native_texture_handle() const {
    return nullptr;
}

std::uint32_t Texture::texture_name() const {
    return 0;
}

Texture::Texture(BitmapSize const* texture_size, PixelFormat texture_format, TextureFlag const* texture_flags, std::uint8_t texture_msaa,
                 bool swaps_red_and_blue)
    : size(*texture_size), flags(*texture_flags), msaa(texture_msaa), format(texture_format),
      swap_red_and_blue(swaps_red_and_blue) {
    level_count = has_flag(*texture_flags, TextureFlag::mipmaps) ? static_cast<std::uint8_t>(GraphTools::mipmap_level_count(*texture_size)) : 1;
    register_renderer_object();
    auto const bytes = !has_flag(flags, TextureFlag::mipmaps) ? texture_byte_size(size.width, size.height, format, msaa) : mipmapped_byte_size(size, format, msaa);
    texture_memory += bytes;
}

Texture::~Texture() {
    auto const bytes = !has_flag(flags, TextureFlag::mipmaps) ? texture_byte_size(size.width, size.height, format, msaa) : mipmapped_byte_size(size, format, msaa);
    texture_memory -= bytes;
    unregister_renderer_object();
}

void Texture::add_extra_data(std::unique_ptr<TextureExtraData> data) {
    if (data == nullptr) {
        return;
    }
    extra_data.insert(extra_data.begin(), std::move(data));
}
}
