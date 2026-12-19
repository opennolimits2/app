#include "engine/texture_load_options.hpp"

#include "engine/scalar_math.hpp"

#include <array>
#include <cstdint>

namespace engine {
void TextureLoadOptions::apply_channel_mix(std::array<std::uint8_t, 8>& ranges, Bitmap* bitmap) const {
    if (values == default_texture_load_options.values) {
        return;
    }
    auto const width = bitmap->size.width;
    auto const height = bitmap->size.height;
    if (width < 1 || height < 1) {
        return;
    }
    for (std::int64_t row = 0; row < height; ++row) {
        for (std::int64_t column = 0; column < width; ++column) {
            auto& pixel = bitmap->pixels[row * width + column];
            auto const word = pixel;
            pixel = mix_channels(ranges, 1, &word);
        }
    }
}
}
