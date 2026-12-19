#include "engine/render_targets.hpp"

#include "engine/renderer.hpp"
#include "engine/texture.hpp"
#include "engine/texture_image.hpp"
#include "engine/texture_image_levels.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace engine {

namespace {

std::shared_ptr<Texture> create_cube_render_texture_with_flags(std::int32_t size, PixelFormat format, TextureFlag* flags,
                                                               TextureFlag render_target_flags) {
    std::array<TextureImageLevels, CUBE_SIDE_COUNT> faces;
    *flags |= render_target_flags;
    TextureImageLevels::fill_cube_faces(faces.data(), size, format, *flags);
    std::shared_ptr<Texture> result;
    if (auto* const renderer = Renderer::instance(); renderer != nullptr) {
        auto texture_flags = *flags | TextureFlag::cube_map;
        result = renderer->create_texture(CUBE_SIDE_COUNT, faces.data(), &texture_flags, 0);
    }
    return result;
}

}

std::shared_ptr<Texture> create_cube_render_texture(std::int32_t size, PixelFormat format, TextureFlag* flags) {
    return create_cube_render_texture_with_flags(size, format, flags, TextureFlag::streaming | TextureFlag::cube_map);
}

std::shared_ptr<Texture> create_cube_render_texture_secondary(std::int32_t size, PixelFormat format, TextureFlag* flags) {
    return create_cube_render_texture_with_flags(size, format, flags, TextureFlag::render_target | TextureFlag::cube_map);
}

}
