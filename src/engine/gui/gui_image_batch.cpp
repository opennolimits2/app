#include "engine/gui/gui_image_batch.hpp"

#include "engine/texture.hpp"
#include "engine/utf8_decoder.hpp"

#include <algorithm>
#include <memory>
#include <string>

namespace engine::gui {
void GuiImageBatch::build_from_text(std::string const* text, std::shared_ptr<TextureGlyphFont> const* text_font) {
    glyphs.clear();
    height = 0.0f;
    width = 0.0f;
    font = *text_font;
    auto* const glyph_font = text_font->get();
    if (glyph_font == nullptr || text->empty()) {
        return;
    }
    Utf8Decoder decoder = {.cursor = text->c_str(), .invalid = false};
    while (auto const character = decoder.next()) {
        if (auto* const glyph = glyph_font->find_glyph(character)) {
            glyphs.push_back(glyph);
        }
    }
    width = glyph_font->text_width(text->c_str());
    height = glyph_font->line_height;
}
}
