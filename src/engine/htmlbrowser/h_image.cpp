#include "engine/htmlbrowser/h_image.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/htmlbrowser/h_rounding.hpp"

#include <cstdint>

namespace engine::htmlbrowser {

HImage::~HImage() = default;

void HImage::paint(gui::Graphics* graphics) {
    if (image == nullptr) {
        return;
    }
    auto const previous_blend_mode = graphics->set_blend_mode(has_alpha ? gui::BlendMode::alpha_blend : gui::BlendMode::copy);
    auto const border = is_link ? link_border_width : border_width;
    auto image_offset = 0;
    if (border >= 1) {
        graphics->set_color(!visited ? 0xffff0000 : 0xff0000ff);
        graphics->draw_thick_rect(&rect, gui::integer_scale() * border);
        image_offset = scaled(static_cast<float>(border));
    }
    graphics->draw_bitmap(rect.x + image_offset, rect.y + image_offset, image.get());
    graphics->set_blend_mode(previous_blend_mode);
}

std::int32_t HImage::natural_width() {
    if (image == nullptr) {
        return 0;
    }
    auto const border = is_link ? link_border_width : border_width;
    return image->size.width + scaled(static_cast<float>(border)) * 2;
}

}
