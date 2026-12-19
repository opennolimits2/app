#include "engine/gui/gui_text_batch_owner.hpp"

#include "engine/gui/gui_batches.hpp"
#include "engine/texture.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>

namespace engine::gui {
GuiTextBatchOwner::~GuiTextBatchOwner() {
    release();
}

void GuiTextBatchOwner::create(std::shared_ptr<Texture> const* texture) {
    release();
    if (batch != nullptr) {
        return;
    }
    Vector2<float> size;
    if (auto const* const texture_object = texture->get(); texture_object != nullptr) {
        size = {.x = static_cast<float>(texture_object->size.width), .y = static_cast<float>(texture_object->size.height)};
    }
    batch = std::make_unique<GuiTextBatch>(GuiTextBatch{
        .font = *texture,
        .first_range = size,
        .color = 0xffffffff,
    });
}

Vector2<float> GuiTextBatchOwner::first_range_size() const {
    if (batch == nullptr) {
        return {};
    }
    return batch->first_range;
}

void GuiTextBatchOwner::set_first_range(Vector2<float> const* range) {
    if (batch == nullptr) {
        return;
    }
    batch->first_range = *range;
}

void GuiTextBatchOwner::set_second_range(Vector2<float> const* range) {
    if (batch == nullptr) {
        return;
    }
    batch->second_range = *range;
}

void GuiTextBatchOwner::set_color(std::uint32_t color) {
    if (batch == nullptr) {
        return;
    }
    batch->color = color;
}

void GuiTextBatchOwner::set_front_layer(bool front_layer) {
    if (batch == nullptr) {
        return;
    }
    batch->front_layer = front_layer;
}
}
