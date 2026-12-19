#include "engine/file_path.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {

IntrusivePointer<Font> skin_font(Skin const* skin, char const* font_name, bool overrides_size, std::int32_t pixel_size) {
    if (skin == nullptr) {
        return {};
    }
    FilePath path;
    std::int32_t found_size = 0;
    auto antialiasing = false;
    auto no_lcd_smooth = false;
    if (!skin->find_font(font_name, &path, &found_size, &antialiasing, &no_lcd_smooth)) {
        return {};
    }
    auto const size = pixel_size >= 1 && overrides_size ? pixel_size : found_size;
    return GuiState::instance()->load_cached_font(path, size, antialiasing, no_lcd_smooth);
}

}
