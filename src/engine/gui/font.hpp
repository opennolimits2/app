#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <type_traits>

namespace engine::gui {
struct RasterFont;

struct Font : RefObject {
    virtual float size() const = 0;
    virtual float height() const = 0;
    virtual float line_spacing() const = 0;
    virtual float ascent() const = 0;
    virtual float text_width(wchar_t const* text, std::size_t length) const = 0;
    virtual RasterFont* as_raster_font() = 0;
};
}
