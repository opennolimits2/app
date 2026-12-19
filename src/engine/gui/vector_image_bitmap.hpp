#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/svg_image.hpp"

namespace engine::gui {
struct VectorImageBitmap : ImageBitmap {
    explicit VectorImageBitmap(SvgImage* source);

private:
    IntrusivePointer<SvgImage> svg_image;

    IntrusivePointer<Bitmap> create_scaled_bitmap(Size const& target, BitmapLoader* loader) const override;
};
}
