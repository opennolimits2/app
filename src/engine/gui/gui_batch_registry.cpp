#include "engine/gui/gui_batch_registry.hpp"

#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/texture_glyph.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <memory>

namespace engine::gui {
GuiBatchRegistry::GuiBatchRegistry(bool head_mounted_mode) : head_mounted(head_mounted_mode) {
}

void GuiBatchRegistry::initialize() {}

float GuiBatchRegistry::batch_depth_offset(bool head_mounted, bool front_layer) {
    if (!head_mounted) {
        return 0.0f;
    }
    if (!front_layer) {
        return -1.0f;
    }
    return -1.01f;
}

void GuiBatchRegistry::render(GuiRenderer* gui_renderer) {
    TextureGlyphFont* bound_font_image = nullptr;
    for (auto* batch : image_batches) {
        if ((batch->color >> 24) == 0) {
            continue;
        }
        auto const opacity = batch->opacity;
        if (!(opacity > 0.0f)) {
            continue;
        }
        auto* font_image = batch->font.get();
        if (font_image == nullptr) {
            continue;
        }
        if (font_image != bound_font_image) {
            if (bound_font_image != nullptr) {
                gui_renderer->end_text_quads();
            }
            gui_renderer->begin_text_quads(font_image);
            bound_font_image = font_image;
        }
        auto offset = batch->offset;
        gui_renderer->set_text_style(batch->color, batch_depth_offset(head_mounted, batch->front_layer));
        for (auto const* glyph : batch->glyphs) {
            if (glyph != nullptr) {
                gui_renderer->draw_glyph(glyph, &offset, opacity);
            }
        }
    }
    if (bound_font_image != nullptr) {
        gui_renderer->end_text_quads();
    }
    std::shared_ptr<Texture> bound_font;
    for (auto* batch : text_batches) {
        auto font = batch->font;
        if (font != nullptr) {
            if (font.get() != bound_font.get()) {
                if (bound_font != nullptr) {
                    gui_renderer->end_textured_quads();
                }
                gui_renderer->begin_textured_quads(font);
                bound_font = font;
            }
            gui_renderer->set_text_style(batch->color, batch_depth_offset(head_mounted, batch->front_layer));
            gui_renderer->draw_rect_quad(&batch->second_range, &batch->first_range);
        }
    }
    if (bound_font != nullptr) {
        gui_renderer->end_textured_quads();
    }
}
}
