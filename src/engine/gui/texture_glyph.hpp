#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::gui {
struct TextureGlyph {
    std::uint32_t character = 0;
    float height = 0.0f;
    float width = 0.0f;
    float offset_y = 0.0f;
    float bottom = 0.0f;
    float offset_x = 0.0f;
    float trailing_space = 0.0f;
    Vector2<float> texcoord_start;
    Vector2<float> texcoord_end;

    Vector2<float> advance_pen(float scale_x, float scale_y, Vector2<float>* pen) const;
    Vector3<float> advance_spatial_pen(Vector3<float> const* right, Vector3<float> const* up, Vector3<float>* pen) const;
};
}
