#include "engine/gui/gui_skin.hpp"

#include <algorithm>
#include <string_view>
#include <vector>

namespace engine::gui {
SkinStyle* SkinClass::find_style(char const* style_name) const {
    if (style_name != nullptr) {
        for (auto const& style : styles) {
            if (style->name == style_name) {
                return style.get();
            }
        }
    }
    if (styles.empty()) {
        return nullptr;
    }
    return styles.front().get();
}
}
