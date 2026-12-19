#pragma once

#include "engine/gui/font.hpp"
#include "engine/htmlbrowser/h_visible_style_key.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::htmlbrowser {
struct HVisibleStyle : RefObject {
    HVisibleStyle(gui::Font* style_font, HVisibleStyleKey const* style_key);
    ~HVisibleStyle() override;

    IntrusivePointer<gui::Font> font;
    std::uint32_t visited_link_color = 0;
    std::uint32_t link_color = 0;
    std::uint32_t text_color = 0;
    std::uint32_t selection_text_color = 0;
    std::int32_t space_width = 0;
    HVisibleStyleKey key;
};
}
