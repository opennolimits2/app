#pragma once

#include "engine/file_path.hpp"

#include <cstdint>

namespace engine::gui {
struct GlyphMetrics {
    std::int32_t pixel_width = 0;
    std::int32_t pixel_height = 0;
    float left_bearing = 0.0f;
    float width = 0.0f;
    float advance = 0.0f;
    float kerning = 0.0f;

    void clear();
};
}
