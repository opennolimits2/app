#include "nolimits/loading_preview_custom_texture_set.hpp"

#include "engine/gui/gui_window_draw.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>

namespace nolimits {

LoadingPreviewCustomTextureSet::LoadingPreviewCustomTextureSet() = default;

LoadingPreviewCustomTextureSet::~LoadingPreviewCustomTextureSet() = default;

std::int32_t LoadingPreviewCustomTextureSet::plane_count() const {
    auto const count = first_texture != nullptr ? 1 : 0;
    return second_texture != nullptr ? count + 1 : count;
}

bool LoadingPreviewCustomTextureSet::plane_info(engine::RendererContext*, std::int32_t plane, engine::gui::CustomTextureInfo* info) {
    if (plane < 0) {
        return false;
    }
    if (plane_count() <= plane) {
        return false;
    }
    auto const& source = plane_infos[static_cast<std::size_t>(plane)];
    info->aspect_ratio = source.aspect_ratio;
    info->draw_mode = source.draw_mode;
    info->layout = source.layout;
    info->texture_count = 1;
    return true;
}

std::shared_ptr<engine::Texture> LoadingPreviewCustomTextureSet::plane_texture(std::int32_t plane, std::int32_t index) const {
    if ((index | plane) == 0) {
        if (first_texture.get() == nullptr) {
            return second_texture;
        }
        return first_texture;
    }
    if (plane == 1 && index == 0) {
        return second_texture;
    }
    return {};
}

std::shared_ptr<engine::Texture> LoadingPreviewCustomTextureSet::overlay_texture(std::int32_t) const {
    return gradient_texture;
}

void LoadingPreviewCustomTextureSet::finish_plane(std::int32_t) {
}

}
