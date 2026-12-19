#pragma once

#include "engine/file_path.hpp"

#include <cstdint>
#include <string>

namespace engine::gui {
struct SkinFont {
    std::string name;
    FilePath file;
    std::int32_t pixel_size = 0;
    bool antialiasing = false;
    bool no_lcd_smooth = false;

    bool operator==(SkinFont const& other) const;
};
}
