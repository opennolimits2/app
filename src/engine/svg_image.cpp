#include "engine/svg_image.hpp"

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/material_shader.hpp"

#include <nanosvg.h>
#include <nanosvgrast.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace engine {
SvgImage::SvgImage(std::string text) : image(nsvgParse(text.data(), "px", 96.0f), nsvgDelete) {
    if (image != nullptr) {
        size = {.width = static_cast<std::int32_t>(std::ceil(image->width)), .height = static_cast<std::int32_t>(std::ceil(image->height))};
    }
}

SvgImage::~SvgImage() = default;

IntrusivePointer<Bitmap> SvgImage::rasterize(BitmapSize const& target) const {
    auto bitmap = create_bitmap();
    bitmap->set_size(target);
    auto const scale = std::min(static_cast<float>(target.width) / image->width, static_cast<float>(target.height) / image->height);
    auto const offset_x = std::round((static_cast<float>(target.width) - image->width * scale) / 2.0f);
    auto const offset_y = std::round((static_cast<float>(target.height) - image->height * scale) / 2.0f);
    std::unique_ptr<NSVGrasterizer, void (*)(NSVGrasterizer*)> const rasterizer(nsvgCreateRasterizer(), nsvgDeleteRasterizer);
    nsvgRasterize(rasterizer.get(), image.get(), offset_x, offset_y, scale, reinterpret_cast<unsigned char*>(bitmap->pixels.get()), target.width,
                  target.height, target.width * 4);
    bitmap->flip_vertical();
    return bitmap;
}

IntrusivePointer<SvgImage> SvgImage::load(JobState& job, FilePath const& path) {
    IntrusivePointer<SvgImage> result;
    std::string text;
    if (!load_text_file(job, path, text, false)) {
        return result;
    }
    result.reset(new SvgImage(std::move(text)));
    if (!result->size.is_valid(false)) {
        job.add_load_error(create_invalid_format_error(path, "Cannot read SVG-File", 1));
        result.reset();
    }
    return result;
}
}
