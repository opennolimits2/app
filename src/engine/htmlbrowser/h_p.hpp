#pragma once

#include "engine/htmlbrowser/h_block.hpp"
#include "engine/htmlbrowser/h_element.hpp"
#include "engine/htmlbrowser/h_visible_style.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::htmlbrowser {
struct HP : HBlock {
    HP(HVisibleStyle* paragraph_style, ParagraphKind paragraph_spacing);
    ~HP() override;

    IntrusivePointer<HVisibleStyle> style;
    ParagraphKind spacing = ParagraphKind::none;
};
}
