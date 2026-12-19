#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/gui/view_iterator_callback.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct RendererContext;
struct Texture;
}

namespace engine::gui {
struct RowSpan;
struct View;

enum class DrawMode {
    none,
    opaque,
    blended,
    video,
    material,
};

enum class CustomTextureLayout {
    fit,
    fit_with_overlay,
    cropped,
    stretched,
};

struct CustomTextureInfo {
    std::int32_t texture_count = 0;
    float aspect_ratio = 1.0f;
    DrawMode draw_mode = DrawMode::opaque;
    CustomTextureLayout layout = CustomTextureLayout::fit;
};

struct GuiQuad {
    float depth = 0.0f;
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;
    std::array<float, 8> texture_coordinates{};
};
}
