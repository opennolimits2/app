#include "engine/gui/gui_image_batch_owner.hpp"

#include "engine/gui/gui_image_batch.hpp"
#include "engine/texture.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>

namespace engine::gui {
GuiImageBatchOwner::~GuiImageBatchOwner() {
    reset();
}

void GuiImageBatchOwner::create_batch() {
    if (batch != nullptr) {
        return;
    }
    batch = std::make_unique<GuiImageBatch>();
    batch->color = 0xff000000;
    batch->opacity = 1.0f;
}

void GuiImageBatchOwner::set_text(std::string const* text, std::shared_ptr<TextureGlyphFont> const* font) {
    if (batch == nullptr) {
        return;
    }
    batch->build_from_text(text, font);
}

void GuiImageBatchOwner::assign_from(GuiImageBatchOwner const* other) {
    auto* const source = other->batch.get();
    if (source == nullptr) {
        return;
    }
    auto* const target = batch.get();
    if (target == nullptr || target == source) {
        return;
    }
    target->glyphs.assign(source->glyphs.begin(), source->glyphs.end());
    target->font = source->font;
    target->height = source->height;
    target->width = source->width;
}

Vector2<float> GuiImageBatchOwner::extent() const {
    if (batch == nullptr) {
        return {};
    }
    return {.x = batch->width, .y = batch->height};
}

void GuiImageBatchOwner::set_offset(float x, float y) {
    if (batch == nullptr) {
        return;
    }
    batch->offset = {.x = x, .y = y};
}

void GuiImageBatchOwner::set_color(std::uint32_t color) {
    if (batch == nullptr) {
        return;
    }
    batch->color = color;
}

void GuiImageBatchOwner::set_front_layer(bool front_layer) {
    if (batch == nullptr) {
        return;
    }
    batch->front_layer = front_layer;
}
}
