#pragma once

#include "engine/gui/texture_glyph_font.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::gui {
struct GuiImageBatch {
    std::shared_ptr<TextureGlyphFont> font;
    std::vector<TextureGlyph*> glyphs;
    Vector2<float> offset;
    std::uint32_t color = 0;
    float opacity = 0.0f;
    float height = 0.0f;
    float width = 0.0f;
    bool registered = false;
    bool front_layer = false;

    GuiImageBatch() = default;
    GuiImageBatch(GuiImageBatch const&) = delete;
    GuiImageBatch& operator=(GuiImageBatch const&) = delete;
    void build_from_text(std::string const* text, std::shared_ptr<TextureGlyphFont> const* text_font);
};
}
