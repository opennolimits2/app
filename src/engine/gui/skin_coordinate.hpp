#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_skin.hpp"

#include <cstdint>
#include <string>

namespace engine {
struct Bitmap;
}

namespace engine::gui {
struct SkinCoordinate {
    SkinAnchor anchor = SkinAnchor::none;
    std::int32_t value = 0;
    SkinScaling scaling = SkinScaling::scaled;

    bool parse(std::string const& text);
    std::int32_t resolve(std::int32_t width, std::int32_t height) const;
    std::int32_t resolve_in_image(std::int32_t width, std::int32_t height, Bitmap const* image) const;
    float resolve_real(float width, float height, float half_width, float half_height) const;
};
}
