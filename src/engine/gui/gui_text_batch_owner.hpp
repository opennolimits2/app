#pragma once

#include "engine/gui/gui_batches.hpp"
#include "engine/gui/texture_glyph_font.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace engine::gui {
struct GuiTextBatchOwner {
    std::unique_ptr<GuiTextBatch> batch;

    GuiTextBatchOwner() = default;
    ~GuiTextBatchOwner();
    void release();
    void create(std::shared_ptr<Texture> const* texture);
    void unregister();
    void register_batch();
    Vector2<float> first_range_size() const;
    void set_first_range(Vector2<float> const* range);
    void set_second_range(Vector2<float> const* range);
    void set_color(std::uint32_t color);
    void set_front_layer(bool front_layer);
};
}
