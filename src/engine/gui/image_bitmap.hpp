#pragma once

#include "engine/bitmap.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

namespace engine {
struct FilePath;
struct JobState;
}

namespace engine::gui {
struct BitmapLoader;
struct ImageView;
struct Size;

struct ImageBitmap : RefObject {
    ~ImageBitmap() override;

    IntrusivePointer<Bitmap> bitmap;
    IntrusivePointer<Bitmap> scaled_bitmap;

    static IntrusivePointer<ImageBitmap> load(JobState& job, FilePath const& path, ImageView const& view);

    Bitmap* scaled(Size const& target, BitmapLoader* loader);

private:
    virtual IntrusivePointer<Bitmap> create_scaled_bitmap(Size const& target, BitmapLoader* loader) const = 0;
};
}
