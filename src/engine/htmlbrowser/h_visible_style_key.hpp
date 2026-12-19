#pragma once

#include "engine/gui/gui_font.hpp"

#include <cstdint>

namespace engine::htmlbrowser {
struct HVisibleStyleKey {
    std::int32_t font_id = 1;
    float size = 1.0f;
    float line_scale = 1.1f;
    bool bold = false;
    bool italic = false;
    bool underline = false;

    HVisibleStyleKey underlined_copy(bool underlined) const {
        auto copy = *this;
        copy.underline = underlined;
        return copy;
    }
};
}
