#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/texture_glyph.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct Texture;

}

namespace engine::gui {

struct GuiMaterialPass;

struct TextureGlyphEntry {
    std::uint32_t character;
    TextureGlyph glyph;
};

struct GlyphFontLayout {
    float baseline = 0.0f;
    float cap_height = 0.0f;
    float x_height = 0.0f;

    bool operator==(GlyphFontLayout const&) const = default;
};

struct TextureGlyphFont {
    explicit TextureGlyphFont(std::shared_ptr<GuiMaterialPass> const& font_owner);
    TextureGlyphFont(TextureGlyphFont const&) = delete;
    TextureGlyphFont& operator=(TextureGlyphFont const&) = delete;
    ~TextureGlyphFont();

    std::shared_ptr<GuiMaterialPass> owner;
    std::shared_ptr<Texture> texture;
    FilePath path;
    float line_height = 0.0f;
    GlyphFontLayout layout;
    std::vector<TextureGlyphEntry> glyphs;

    TextureGlyph* find_glyph(std::uint32_t character) const;
    float text_width(char const* text) const;
    bool load(FilePath const& font_path, float requested_line_height, GlyphFontLayout const& requested_layout);
    TextureGlyph* exact_glyph(std::uint32_t character) const;
};

}
