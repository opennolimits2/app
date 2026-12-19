#include "engine/htmlbrowser/h_hr.hpp"

#include "engine/gui/gui_graphics.hpp"

#include <cstdint>

namespace engine::htmlbrowser {

namespace {


}

void HHr::paint(gui::Graphics* graphics) {
    graphics->set_color(0xff474747);
    graphics->draw_line(rect.x, rect.y, rect.x + rect.width, rect.y);
    graphics->set_color(0xffd8d8d8);
    graphics->draw_line(rect.x, rect.y + 1, rect.x + rect.width, rect.y + 1);
}

std::int32_t HHr::natural_width() {
    return 0;
}

}
