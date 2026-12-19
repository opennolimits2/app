#pragma once

#include "engine/gui/custom_texture_set.hpp"
#include "engine/gui/gui_window_draw.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
struct Bitmap;
struct Texture;
struct RendererContext;
}

namespace nolimits {
struct LoadingPreviewCustomTextureSet : engine::gui::CustomTextureSet {
    LoadingPreviewCustomTextureSet();
    ~LoadingPreviewCustomTextureSet() override;
    std::int32_t plane_count() const override;
    bool plane_info(engine::RendererContext* context, std::int32_t plane, engine::gui::CustomTextureInfo* info) override;
    std::shared_ptr<engine::Texture> plane_texture(std::int32_t plane, std::int32_t index) const override;
    std::shared_ptr<engine::Texture> overlay_texture(std::int32_t plane) const override;
    void finish_plane(std::int32_t plane) override;
    void assign_blurred_texture(engine::Bitmap* source);

    std::shared_ptr<engine::Texture> first_texture;
    std::shared_ptr<engine::Texture> second_texture;
    std::shared_ptr<engine::Texture> gradient_texture;
    std::array<engine::gui::CustomTextureInfo, 2> plane_infos;
};
}
