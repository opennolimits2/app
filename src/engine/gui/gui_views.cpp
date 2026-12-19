#include "engine/gui/gui_views.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/gui/image_map_view.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/raster_image_bitmap.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <utility>

namespace engine::gui {

namespace {

constexpr std::uint32_t image_cursor_blocking_flags = static_cast<std::uint32_t>(ImageFlag::keep_proportions) |
                                                      static_cast<std::uint32_t>(ImageFlag::low_quality_scale) |
                                                      static_cast<std::uint32_t>(ImageFlag::repeat_mode);

}

IntrusivePointer<ImageBitmap> make_image_bitmap(Bitmap* source, bool copies_source) {
    return IntrusivePointer<ImageBitmap>{new RasterImageBitmap(source, copies_source)};
}

bool ImageView::mouse_moved(Point const* point) {
    auto const flags = image_flags;
    auto const hovered = View::mouse_moved(point);
    if ((flags & image_flag_bit(ImageFlag::mouse_events_disabled)) != 0) {
        return hovered;
    }
    if (!is_enabled()) {
        return false;
    }
    auto const x = point->x;
    if (x < 0) {
        return false;
    }
    auto const y = point->y;
    if (y >= rect.height || y < 0 || x >= rect.width) {
        return false;
    }
    if ((image_flags & image_cursor_blocking_flags) != 0 || image == nullptr) {
        return false;
    }
    auto const* bitmap = image->scaled_bitmap != nullptr ? image->scaled_bitmap.get() : image->bitmap.get();
    if (bitmap == nullptr) {
        return false;
    }
    if (x >= bitmap->size.width || y >= bitmap->size.height) {
        return false;
    }
    auto const index = static_cast<std::int64_t>(bitmap->size.width) * static_cast<std::uint32_t>(y) + static_cast<std::uint32_t>(x);
    return (bitmap->pixels[index] & 0x80000000u) != 0;
}

bool ImageMapView::pixel_at(Point const* point, std::uint32_t* color) const {
    auto const x = point->x;
    if (x < 0) {
        return false;
    }
    auto const y = point->y;
    if (y >= rect.height || y < 0 || x >= rect.width) {
        return false;
    }
    if ((image_flags & image_cursor_blocking_flags) != 0 || image == nullptr) {
        return false;
    }
    auto const* bitmap = image->scaled_bitmap != nullptr ? image->scaled_bitmap.get() : image->bitmap.get();
    if (bitmap == nullptr) {
        return false;
    }
    if (x >= bitmap->size.width || y >= bitmap->size.height) {
        return false;
    }
    auto const index = static_cast<std::int64_t>(bitmap->size.width) * static_cast<std::uint32_t>(y) + static_cast<std::uint32_t>(x);
    *color = bitmap->pixels[index];
    return true;
}

bool ImageView::mouse_cursor(Point const* point, IntrusivePointer<SystemCursor>* cursor) {
    if (point->x < 0 || point->y >= rect.height || point->y < 0 || point->x >= rect.width) {
        return false;
    }
    if ((image_flags & image_cursor_blocking_flags) != 0 || image == nullptr) {
        return false;
    }
    auto const* bitmap = image->scaled_bitmap != nullptr ? image->scaled_bitmap.get() : image->bitmap.get();
    if (bitmap == nullptr || point->x >= bitmap->size.width || point->y >= bitmap->size.height) {
        return false;
    }
    if ((bitmap->pixels[static_cast<std::int64_t>(bitmap->size.width) * point->y + point->x] & 0x80000000) == 0) {
        return false;
    }
    IntrusivePointer<SystemCursor> created;
    if ((image_flags & image_flag_bit(ImageFlag::hand_cursor)) != 0) {
        created = SystemCursor::for_type(SystemCursorType::pointing_hand);
    }
    *cursor = std::move(created);
    return true;
}

}
