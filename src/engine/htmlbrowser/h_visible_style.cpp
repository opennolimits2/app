#include "engine/htmlbrowser/h_visible_style_key.hpp"
#include "engine/htmlbrowser/h_visible_style.hpp"

#include "engine/htmlbrowser/h_rounding.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <memory>
#include <new>

namespace engine::htmlbrowser {

namespace {

constexpr std::array<wchar_t, 2> SPACE = {L' ', L'\0'};

}

HVisibleStyle::HVisibleStyle(gui::Font* style_font, HVisibleStyleKey const* style_key)
    : font(IntrusivePointer<gui::Font>::retained(style_font)),
      visited_link_color(0xff7c47ae),
      link_color(0xffa83a30),
      text_color(0xff000000),
      selection_text_color(0xffffffff),
      key(*style_key) {
    space_width = rounded_half_away_from_zero(style_font->text_width(SPACE.data(), 1));
}

HVisibleStyle::~HVisibleStyle() = default;

}
