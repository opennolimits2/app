#include "engine/gui/raster_image_bitmap.hpp"

#include "engine/bitmap.hpp"
#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {
RasterImageBitmap::RasterImageBitmap(Bitmap* source, bool copies_source) {
    if (source == nullptr) {
        return;
    }
    if (!copies_source) {
        bitmap = IntrusivePointer<Bitmap>::retained(source);
        return;
    }
    auto* const copy = new Bitmap();
    bitmap.reset(copy);
    copy->assign(*source);
}

IntrusivePointer<Bitmap> RasterImageBitmap::create_scaled_bitmap(Size const& target, BitmapLoader* loader) const {
    if (loader != nullptr) {
        return bitmap_reference(loader->cached_scaled_bitmap(bitmap.get(), &target));
    }
    return scale_gui_bitmap(bitmap.get(), &target);
}
}
