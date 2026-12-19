#pragma once

#include "engine/gui/font_lcd_mode.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <freetype/freetype.h>
#include <memory>
#include <vector>

namespace engine {
struct File;
struct JobState;
}

namespace engine::gui {
struct FontFace;

constexpr std::size_t FREE_TYPE_LIBRARY_COUNT = 5;

struct FreeTypeLibrary {
    std::weak_ptr<FreeTypeLibrary> self;
    FT_Library library = nullptr;
    std::vector<std::weak_ptr<FontFace>> faces;
    FontLcdMode lcd_mode = FontLcdMode::none;

    explicit FreeTypeLibrary(FontLcdMode mode);
    ~FreeTypeLibrary();

    std::shared_ptr<FontFace> load_face(JobState& job, File* file, std::int32_t pixel_size, bool antialiasing, bool no_lcd_smoothing);
};

std::array<std::weak_ptr<FreeTypeLibrary>, FREE_TYPE_LIBRARY_COUNT>& free_type_libraries();

inline bool is_expired(std::weak_ptr<FontFace> const& face) {
    return face.expired();
}
}
