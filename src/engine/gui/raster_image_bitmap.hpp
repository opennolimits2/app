#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {
struct RasterImageBitmap : ImageBitmap {
    RasterImageBitmap(Bitmap* source, bool copies_source);

private:
    IntrusivePointer<Bitmap> create_scaled_bitmap(Size const& target, BitmapLoader* loader) const override;
};
}
