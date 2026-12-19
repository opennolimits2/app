#include "engine/htmlbrowser/h_table_cell.hpp"

#include "engine/gui/gui_graphics.hpp"
#include "engine/htmlbrowser/h_rounding.hpp"

#include <algorithm>
#include <cstdint>

namespace engine::htmlbrowser {

HTableCell::~HTableCell() = default;

void HTableCell::paint(gui::Graphics* graphics) {
    if (!has_box) {
        return;
    }
    auto const& element = rect;
    graphics->set_color(0xff000000u);
    graphics->draw_line(element.x, element.y, element.x + element.width - 1, element.y);
    graphics->draw_line(element.x, element.y + 1, element.x, element.y + element.height - 1);
    graphics->set_color(0xffb2b2b2u);
    graphics->draw_line(element.x, element.y + element.height - 1, element.x + element.width, element.y + element.height - 1);
    graphics->draw_line(element.x + element.width - 1, element.y, element.x + element.width - 1, element.y + element.height - 1);
}

std::int32_t HTableCell::natural_width() {
    std::int32_t widest = 0;
    for (auto const& child : children) {
        widest = std::max(widest, child->natural_width());
    }
    auto const content = !has_box ? widest : widest + scaled(1.0f) * 2;
    auto const border_width = padding > 0 ? scaled(static_cast<float>(padding)) * 2 : 0;
    return border_width + content;
}

}
