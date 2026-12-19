#pragma once

#include "engine/gui/texture_glyph_font.hpp"
#include "engine/partial_texture.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::gui {
struct GuiRenderer;
struct WindowFocusState;

struct GuiTextBatch {
    std::shared_ptr<Texture> font;
    Vector2<float> first_range;
    Vector2<float> second_range;
    std::uint32_t color = 0;
    bool registered = false;
    bool front_layer = false;
};
}
