#include "engine/gui/image_map_view.hpp"

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/raster_image_bitmap.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material_shader.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace engine::gui {
ImageMapView::ImageMapView() : ImageView(0) {}

ImageMapView::~ImageMapView() = default;

void ImageMapView::reserve_images(std::size_t count) {
    value_images.reserve(count);
}

void ImageMapView::load_image(JobState& job, FilePath const& path, std::int32_t value) {
    auto const loaded = load_bitmap(job, path);
    set_value_image(loaded.get(), value);
}

void ImageMapView::set_value_image(Bitmap* bitmap, std::int32_t value) {
    auto const found = std::ranges::lower_bound(value_images, value, {}, &ImageMapEntry::value);
    auto const exists = found != value_images.end() && found->value == value;
    if (bitmap != nullptr) {
        IntrusivePointer<ImageBitmap> image{new RasterImageBitmap(bitmap, false)};
        if (exists) {
            found->image = std::move(image);
        } else {
            value_images.insert(found, {.value = value, .image = std::move(image)});
        }
    } else if (exists) {
        value_images.erase(found);
    }
    auto const current = integer_value();
    set_image(image_for_value(current));
}

char const* ImageMapView::skin_class_name() const {
    return "imagemapView";
}

ImageMapView* ImageMapView::as_image_map_view() {
    return this;
}

ImageBitmap* ImageMapView::image_for_value(std::int32_t value) const {
    auto const found = std::ranges::lower_bound(value_images, value, {}, &ImageMapEntry::value);
    if (found == value_images.end() || value < found->value) {
        return nullptr;
    }
    return found->image.get();
}

void ImageMapView::set_integer_value(std::int32_t new_value) {
    View::set_integer_value(new_value);
    if (image_for_value(new_value) == image.get()) {
        return;
    }
    set_image(image_for_value(new_value));
}
}
