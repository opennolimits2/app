#include "engine/gui/image_bitmap.hpp"

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/raster_image_bitmap.hpp"
#include "engine/gui/vector_image_bitmap.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/string_tools.hpp"
#include "engine/svg_image.hpp"

namespace engine::gui {
ImageBitmap::~ImageBitmap() = default;

Bitmap* ImageBitmap::scaled(Size const& target, BitmapLoader* loader) {
    if (scaled_bitmap == nullptr || scaled_bitmap->size.width != target.width || scaled_bitmap->size.height != target.height) {
        scaled_bitmap = create_scaled_bitmap(target, loader);
    }
    return scaled_bitmap.get();
}

IntrusivePointer<ImageBitmap> ImageBitmap::load(JobState& job, FilePath const& path, ImageView const& view) {
    IntrusivePointer<ImageBitmap> result;
    auto extension = path.extension();
    to_lower(extension);
    if (extension == ".svg") {
        auto loaded = SvgImage::load(job, path);
        if (loaded != nullptr) {
            result.reset(new VectorImageBitmap(loaded.get()));
        }
        return result;
    }
    auto loaded = view.load_bitmap(job, path);
    if (loaded != nullptr) {
        result.reset(new RasterImageBitmap(loaded.get(), false));
    }
    return result;
}
}
