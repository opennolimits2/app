#include "engine/file_path.hpp"
#include "engine/gui/gui_material_pass.hpp"
#include "engine/gui/texture_glyph_font.hpp"

#include <memory>

namespace engine::gui {

std::shared_ptr<TextureGlyphFont> load_font_file(GuiMaterialPass* pass, FilePath const* path, float line_height, GlyphFontLayout const& layout) {
    auto& cache = pass->font_cache;
    for (auto const& entry : cache) {
        auto candidate = entry.lock();
        if (candidate == nullptr) {
            continue;
        }
        if (candidate->path.text == path->text && candidate->line_height == line_height && candidate->layout == layout) {
            return candidate;
        }
    }
    auto font = std::make_shared<TextureGlyphFont>(pass->shared_from_this());
    if (!font->load(*path, line_height, layout)) {
        return {};
    }
    cache.emplace_back(font);
    return font;
}
}
