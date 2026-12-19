#pragma once

#include "engine/bitmap_size.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct Bitmap;
}

namespace engine::gui {

struct MenuItemIcons {
    IntrusivePointer<Bitmap> source;
    std::array<IntrusivePointer<Bitmap>, 4> scaled;
    BitmapSize size;
    float dark_gamma = 1.0f;
    float dark_scale = -1.0f;
    float dark_offset = 1.0f;
    bool adjusts_for_dark_skin = false;

    Bitmap* icon(bool is_enabled);
    Bitmap* icon(bool is_enabled, BitmapSize const& icon_size);
    void set_from_bitmap(engine::Bitmap* bitmap, std::int32_t width, std::int32_t height);
    void set_dark_skin_adjustment(float gamma, float scale, float offset, bool adjusts);
    float aspect_ratio() const;
};
}
