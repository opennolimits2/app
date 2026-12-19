#include "engine/gui/texture_glyph.hpp"

#include "engine/dynamic_draw.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/texture_glyph_font.hpp"
#include "engine/vector.hpp"

namespace engine::gui {
Vector2<float> TextureGlyph::advance_pen(float scale_x, float scale_y, Vector2<float>* pen) const {
    auto const pen_x = pen->x;
    auto const pen_y = pen->y;
    auto const y = offset_y * scale_y + pen_y;
    auto const x = offset_x * scale_x + pen_x;
    auto const horizontal_advance = width + trailing_space;
    pen->x = horizontal_advance * scale_x + x;
    return {.x = x, .y = y};
}

Vector3<float> TextureGlyph::advance_spatial_pen(Vector3<float> const* right, Vector3<float> const* up, Vector3<float>* pen) const {
    auto const shifted_z = offset_x * right->z;
    auto const pen_z = shifted_z + pen->z;
    pen->z = pen_z;
    auto const lowered_z = offset_y * up->z;
    auto const origin_z = pen_z - lowered_z;
    auto const horizontal_advance = width + trailing_space;
    auto const advanced_z = horizontal_advance * right->z;
    auto const shifted_x = right->x * offset_x;
    auto const shifted_y = right->y * offset_x;
    auto const pen_x = shifted_x + pen->x;
    auto const pen_y = shifted_y + pen->y;
    pen->x = pen_x;
    pen->y = pen_y;
    auto const lowered_x = up->x * offset_y;
    auto const lowered_y = up->y * offset_y;
    auto const origin_x = pen_x - lowered_x;
    auto const origin_y = pen_y - lowered_y;
    auto const advanced_x = right->x * horizontal_advance;
    auto const advanced_y = right->y * horizontal_advance;
    pen->x = pen_x + advanced_x;
    pen->y = pen_y + advanced_y;
    pen->z = pen_z + advanced_z;
    return {.x = origin_x, .y = origin_y, .z = origin_z};
}
}
