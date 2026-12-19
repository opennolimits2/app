#include "engine/render_buffer.hpp"
#include "engine/render_targets.hpp"

#include "engine/gui/gui_types.hpp"
#include "engine/renderer.hpp"
#include "engine/shared_resource.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_image_levels.hpp"
#include "engine/texture_load_options.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
namespace {
constexpr TextureFlag constant_color_flags = TextureFlag::no_compress;
constexpr TextureFlag constant_color_tinted_flags = TextureFlag::srgb | TextureFlag::no_compress;
constexpr std::uint32_t alpha_mask = 0xff;
constexpr std::uint32_t color_mask = 0xffff00;

bool tinted_color(std::uint32_t color) {
    if ((color & alpha_mask) == alpha_mask) {
        return (color_mask & ~color) != 0;
    }
    if ((color & alpha_mask) != 0) {
        return true;
    }
    return (color & color_mask) != 0;
}
}

std::shared_ptr<Texture> create_render_texture(gui::Size const* size, PixelFormat format, TextureFlag* flags, std::uint8_t msaa) {
    *flags |= TextureFlag::render_target;
    TextureImageLevels levels(size->width, size->height, format);
    auto const created_flags = *flags;
    auto result = levels.create_texture(&created_flags, msaa);
    return result;
}

std::shared_ptr<Texture> create_shared_render_texture(PixelFormat format, gui::Size const* size, TextureFlag* flags, std::int32_t slot,
                                                      std::uint8_t msaa) {
    ScopedSharedResourceKey scoped;
    *flags |= TextureFlag::render_target;
    auto const description = shared_resource_key_data(*size, *flags, slot, msaa, format);
    build_shared_resource_key(scoped.key, render_texture_resource_class(), description.size(), description.data());
    if (auto cached = get_shared_texture(scoped.key); cached != nullptr) {
        return cached;
    }
    TextureImageLevels levels(size->width, size->height, format);
    auto const created_flags = *flags | TextureFlag::render_target;
    auto result = levels.create_texture(&created_flags, msaa);
    if (result != nullptr) {
        register_shared_resource(scoped.key, result);
    }
    return result;
}

std::shared_ptr<RenderBuffer> create_shared_render_buffer(PixelFormat format, bool srgb, gui::Size const* size, std::int32_t slot,
                                                          std::uint8_t msaa) {
    ScopedSharedResourceKey scoped;
    auto const description = shared_resource_key_data(*size, slot, msaa, format, srgb);
    build_shared_resource_key(scoped.key, render_buffer_resource_class(), description.size(), description.data());
    if (auto cached = get_shared_resource_as<RenderBuffer>(scoped.key); cached != nullptr) {
        return cached;
    }
    auto result = Renderer::instance()->create_render_buffer(format, srgb, size, msaa);
    if (result != nullptr) {
        register_shared_resource(scoped.key, result);
    }
    return result;
}

std::shared_ptr<Texture> create_constant_color_texture(std::uint32_t color, bool check_alpha) {
    ScopedSharedResourceKey scoped;
    auto const tinted = check_alpha && tinted_color(color);
    auto const description = shared_resource_key_data(color, tinted);
    build_shared_resource_key(scoped.key, constant_color_resource_class(), description.size(), description.data());
    if (auto cached = get_shared_texture(scoped.key); cached != nullptr) {
        return cached;
    }
    BitmapSize const size = {.width = 1, .height = 1};
    auto const flags = tinted ? constant_color_tinted_flags : constant_color_flags;
    auto result = create_bitmap_texture(&size, PixelFormat::rgba8, &flags, PixelFormat::rgba8, &color, 1);
    if (result != nullptr) {
        register_shared_resource(scoped.key, result);
    }
    return result;
}
}

