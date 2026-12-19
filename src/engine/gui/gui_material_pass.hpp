#pragma once

#include "engine/dynamic_draw.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct FilePath;
struct JobState;
struct RendererContext;
struct Shader;
}

namespace engine::gui {
struct TextureGlyphFont;
struct GlyphFontLayout;

struct GuiMaterialPass : std::enable_shared_from_this<GuiMaterialPass> {
    std::array<std::shared_ptr<Shader>, 3> glyph_shaders;
    std::vector<std::weak_ptr<TextureGlyphFont>> font_cache;
    std::uint16_t state = 0x203;
    std::uint8_t packed_color_mode = 1;
    DynamicDraw* update(RendererContext* context, DynamicDraw* draw, void* font);
    void set_color(DynamicDraw* draw, std::uint32_t color) const;
};

DynamicDraw* begin_gui_material_pass(GuiMaterialPass* pass, RendererContext* context, std::uint32_t inverted_overlay, void* font);

std::shared_ptr<TextureGlyphFont> load_font_file(GuiMaterialPass* pass, FilePath const* path, float line_height, GlyphFontLayout const& layout);
}
