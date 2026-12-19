#include "engine/texture_image_levels.hpp"

#include "engine/allege.hpp"
#include "engine/border_cookie_clip_texture_extra_data.hpp"
#include "engine/graph_tools_bitmap.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/shared_resource.hpp"
#include "engine/texture.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_extra_data.hpp"
#include "engine/texture_image.hpp"
#include "engine/vector.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace engine {
void TextureImageLevels::fill_cube_faces(TextureImageLevels* faces, std::int32_t size, PixelFormat format, TextureFlag flags) {
    auto with_mipmaps = false;
    if (has_flag(flags, TextureFlag::mipmaps)) {
        ASSERT(size > 0 && std::has_single_bit(static_cast<std::uint32_t>(size)));
        with_mipmaps = size >= 2;
    }
    for (std::int32_t face = 0; face < CUBE_SIDE_COUNT; ++face) {
        auto& levels = faces[face];
        levels.add(std::make_unique<TextureImage>(size, size, format));
        if (!with_mipmaps) {
            continue;
        }
        auto level_size = size;
        do {
            level_size = level_size / 2;
            levels.add(std::make_unique<TextureImage>(level_size, level_size, format));
        } while (static_cast<std::uint32_t>(level_size + 1) >= 3);
    }
}

PixelFormat TextureImageLevels::level_format(std::int32_t index) const {
    if (index < 0 || count <= index) {
        return PixelFormat::none;
    }
    return levels[static_cast<std::uint32_t>(index)]->format;
}

BitmapSize TextureImageLevels::level_size(std::int32_t index) const {
    if (index < 0 || count <= index) {
        return {};
    }
    return levels[static_cast<std::uint32_t>(index)]->size;
}

TextureImageLevels::TextureImageLevels(std::int32_t width, std::int32_t height, PixelFormat image_format) : count(1) {
    levels[0] = std::make_unique<TextureImage>(width, height, image_format);
}

void TextureImageLevels::clear() {
    auto const previous_count = count;
    for (std::int32_t index = 0; index < previous_count; ++index) {
        levels[static_cast<std::size_t>(index)].reset();
    }
    count = 0;
}

void TextureImageLevels::add(std::unique_ptr<TextureImage> image) {
    auto const index = count;
    if (index > MAXIMUM_TEXTURE_IMAGE_LEVELS - 1) {
        return;
    }
    count = index + 1;
    levels[static_cast<std::size_t>(index)] = std::move(image);
}

void TextureImageLevels::remove(std::int32_t index) {
    if (index < 0 || count <= index) {
        return;
    }
    levels[static_cast<std::size_t>(index)].reset();
    for (auto next = index + 1; next < count; ++next) {
        levels[static_cast<std::size_t>(next - 1)] = std::move(levels[static_cast<std::size_t>(next)]);
    }
    levels[static_cast<std::size_t>(count - 1)].reset();
    --count;
}

namespace {

bool has_color_pixels(TextureImage const& image) {
    if (image.data() == nullptr || image.size.width < 1 || image.size.height < 1) {
        return false;
    }
    return image.format == PixelFormat::rgba8 || image.format == PixelFormat::bgra8;
}

void add_coordinate_bounds(Texture& texture, TextureImage const& image) {
    auto const pitch = image.pitch / 4;
    GraphTools::BitmapRectangle colored;
    GraphTools::colored_bounds(image.size.width, image.size.height, pitch, image.data(), colored);
    auto created = std::make_unique<BorderCookieClipTextureExtraData>();
    auto const width = static_cast<float>(image.size.width);
    auto const height = static_cast<float>(image.size.height);
    created->bounds = {.x = static_cast<float>(colored.x) / width,
                       .y = static_cast<float>(colored.x + colored.width) / width,
                       .z = static_cast<float>(colored.y) / height,
                       .w = static_cast<float>(colored.y + colored.height) / height};
    texture.add_extra_data(std::move(created));
}
}

std::shared_ptr<Texture> TextureImageLevels::create_texture(TextureFlag const* flags, std::uint8_t msaa) {
    std::shared_ptr<Texture> result;
    auto* const renderer = Renderer::instance();
    if (renderer == nullptr) {
        return result;
    }
    auto texture_flags = *flags;
    result = renderer->create_texture(1, this, &texture_flags, msaa);
    if (result == nullptr || !has_flag(*flags, TextureFlag::coordinate_bounds) || count < 1) {
        return result;
    }
    auto const* const image = levels[0].get();
    if (image == nullptr || !has_color_pixels(*image)) {
        return result;
    }
    add_coordinate_bounds(*result, *image);
    return result;
}
}
