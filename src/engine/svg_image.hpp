#pragma once

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <memory>
#include <string>

struct NSVGimage;

namespace engine {
struct FilePath;
struct JobState;

struct SvgImage : RefObject {
    explicit SvgImage(std::string text);
    ~SvgImage() override;

    BitmapSize size;

    static IntrusivePointer<SvgImage> load(JobState& job, FilePath const& path);

    IntrusivePointer<Bitmap> rasterize(BitmapSize const& target) const;

private:
    std::unique_ptr<NSVGimage, void (*)(NSVGimage*)> image;
};
}
