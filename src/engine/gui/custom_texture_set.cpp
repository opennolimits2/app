#include "engine/gui/custom_texture_set.hpp"

#include "engine/gui/gui_window_draw.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <memory>
#include <span>

namespace engine::gui {
CustomTextureSet::~CustomTextureSet() = default;

std::shared_ptr<Texture> CustomTextureSet::overlay_texture(std::int32_t) const {
    return {};
}
}
