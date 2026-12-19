#include "engine/gui/skin_font.hpp"

namespace engine::gui {
bool SkinFont::operator==(SkinFont const& other) const {
    return name == other.name && file.text == other.file.text && pixel_size == other.pixel_size && antialiasing == other.antialiasing &&
           no_lcd_smooth == other.no_lcd_smooth;
}
}
