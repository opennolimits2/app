#pragma once

#include "engine/gui/gui_image_batch.hpp"
#include "engine/gui/texture_glyph_font.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace engine::gui {
struct GuiImageBatchOwner {
    std::unique_ptr<GuiImageBatch> batch;

    void reset();
    GuiImageBatchOwner() = default;
    ~GuiImageBatchOwner();
    void create_batch();
    void unregister();
    void register_batch();
    void set_text(std::string const* text, std::shared_ptr<TextureGlyphFont> const* font);
    void assign_from(GuiImageBatchOwner const* other);
    Vector2<float> extent() const;
    void set_offset(float x, float y);
    void set_color(std::uint32_t color);
    void set_front_layer(bool front_layer);
};
}
