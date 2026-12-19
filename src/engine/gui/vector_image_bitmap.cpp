#include "engine/gui/vector_image_bitmap.hpp"

#include "engine/bitmap.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/svg_image.hpp"

namespace engine::gui {
VectorImageBitmap::VectorImageBitmap(SvgImage* source) : svg_image(IntrusivePointer<SvgImage>::retained(source)) {
    bitmap = source->rasterize(source->size);
}

IntrusivePointer<Bitmap> VectorImageBitmap::create_scaled_bitmap(Size const& target, BitmapLoader*) const {
    return svg_image->rasterize({.width = target.width, .height = target.height});
}
}
