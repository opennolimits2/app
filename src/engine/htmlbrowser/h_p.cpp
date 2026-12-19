#include "engine/htmlbrowser/h_p.hpp"

namespace engine::htmlbrowser {

HP::HP(HVisibleStyle* paragraph_style, ParagraphKind paragraph_spacing)
    : style(IntrusivePointer<HVisibleStyle>::retained(paragraph_style)), spacing(paragraph_spacing) {}

HP::~HP() = default;

}
