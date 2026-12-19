#include "engine/htmlbrowser/h_li.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/htmlbrowser/h_rounding.hpp"

#include <algorithm>
#include <cstdint>
#include <new>

namespace engine::htmlbrowser {

namespace {

constexpr float MARKER_SCALE = 7.0f;

}

HLI::HLI(ListMarker item_marker, HVisibleStyle* item_style) : style(IntrusivePointer<HVisibleStyle>::retained(item_style)), marker(item_marker) {}

HLI::~HLI() = default;

std::int32_t HLI::natural_width() {
    auto width = HBlock::natural_width();
    if (marker != ListMarker::none) {
        width += scaled(MARKER_SCALE);
    }
    return width + scaled(8.0f);
}

void HLI::paint(gui::Graphics* graphics) {
    if (marker == ListMarker::none) {
        return;
    }
    auto const marker_size = scaled(MARKER_SCALE);
    std::int32_t offset = 0;
    if (style != nullptr) {
        auto const spare = rounded_half_away_from_zero(style->font->line_spacing()) - marker_size;
        if (spare > 0) {
            offset = spare / 2;
        }
    }
    auto const previous_blend_mode = graphics->set_blend_mode(gui::BlendMode::copy);
    graphics->set_color(0xff000000);
    gui::Rect const bounds = {
        .x = rect.x,
        .y = rect.y + offset,
        .width = marker_size,
        .height = marker_size,
    };
    auto const radius = marker_size / 2;
    if (marker == ListMarker::circle) {
        graphics->draw_rounded_rect(&bounds, radius, gui::integer_scale());
    } else {
        graphics->fill_rounded_rect(&bounds, radius);
    }
    graphics->set_blend_mode(previous_blend_mode);
}

}
