#include "engine/htmlbrowser/h_element.hpp"

#include <cstdint>
#include <string>

namespace engine::htmlbrowser {

HElement::~HElement() = default;

bool HElement::find_anchor(std::string const&, std::int32_t*, std::int32_t*) {
    return false;
}

void HElement::paint(gui::Graphics*) {
}

std::int32_t HElement::natural_width() {
    return 0;
}

bool HElement::intersects(gui::Rect const*) {
    return false;
}

std::int32_t HElement::character_index_at(gui::Point const*) {
    return -1;
}

std::int32_t HElement::closest_start_index(gui::Point const*, gui::Point*) {
    return -1;
}

std::int32_t HElement::closest_end_index(gui::Point const*, gui::Point*) {
    return -1;
}

bool HElement::clear_selection() {
    return false;
}

bool HElement::update_selection(TextRange const*, SelectionPhase*, std::string*) {
    return false;
}

TextRange HElement::word_at(std::int32_t) {
    return {};
}

}
