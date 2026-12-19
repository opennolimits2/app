#include "engine/light_attenuation_texture.hpp"

#include "engine/bitmap_size.hpp"
#include "engine/pixel_format.hpp"
#include "engine/renderer.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_load_options.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
namespace {
constexpr std::int32_t LIGHT_ATTENUATION_TEXTURE_SLOT = 9;
constexpr std::int32_t LIGHT_ATTENUATION_TEXTURE_WIDTH = 128;
constexpr BitmapSize LIGHT_ATTENUATION_TEXTURE_SIZE = {.width = LIGHT_ATTENUATION_TEXTURE_WIDTH, .height = 1};
constexpr TextureFlag light_attenuation_texture_flags = clamped_texture_flags | TextureFlag::no_compress | TextureFlag::no_resize;

std::uint16_t light_attenuation_value(std::int32_t index) {
    auto const distance = static_cast<float>(index) / 127.0f;
    auto const falloff = 1.0f / (1.0f + 15.0f * distance);
    auto const attenuation = 1.0666667f * falloff + -0.06666667f;
    auto const scaled = attenuation > 0.0f ? std::fmin(attenuation, 1.0f) * 65535.0f : 0.0f;
    auto const rounded = scaled + (scaled >= 0.0f ? 0.5f : -0.49999988f);
    return static_cast<std::uint16_t>(static_cast<std::uint32_t>(rounded));
}
}

void create_light_attenuation_texture() {
    release_global_textures(LIGHT_ATTENUATION_TEXTURE_SLOT, 1);
    auto const values = std::make_unique_for_overwrite<std::uint16_t[]>(LIGHT_ATTENUATION_TEXTURE_WIDTH);
    for (std::int32_t index = 0; index < LIGHT_ATTENUATION_TEXTURE_WIDTH; ++index) {
        values[static_cast<std::size_t>(index)] = light_attenuation_value(index);
    }
    auto const size = LIGHT_ATTENUATION_TEXTURE_SIZE;
    auto const flags = light_attenuation_texture_flags;
    auto const format = engine::core_profile_context() ? PixelFormat::r16 : PixelFormat::luminance16;
    auto const texture = create_bitmap_texture(&size, format, &flags, format, values.get(),
                                               LIGHT_ATTENUATION_TEXTURE_WIDTH);
    set_global_texture(LIGHT_ATTENUATION_TEXTURE_SLOT, texture);
}
}
