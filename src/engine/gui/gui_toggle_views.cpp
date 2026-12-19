#include "engine/gui/check_box_view.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/radio_button_view.hpp"

#include <cmath>
#include <cstdint>

namespace engine::gui {

namespace {

Size text_extent(View const& view, Font const* font, Point const& text_offset, Size size) {
    if (font == nullptr) {
        return size;
    }
    auto const& text = view.wide_text;
    if (text.empty()) {
        return size;
    }
    auto const width = static_cast<std::int32_t>(std::ceil(font->text_width(text.data(), text.size())));
    auto const height = static_cast<std::int32_t>(std::ceil(font->height()));
    auto const offset_width = std::max(text_offset.x, 0) + width;
    auto const offset_height = std::max(text_offset.y, 0) + height;
    return {
        .width = size.width > offset_width ? size.width : offset_width,
        .height = size.height > offset_height ? size.height : offset_height,
    };
}

}

namespace {

bool pressed_inside(Point const* point, Rect const& rect) {
    auto const margin = static_cast<std::int32_t>(std::ceil(scale() * 3.0f));
    auto const x = point->x;
    if (x < -margin) {
        return false;
    }
    auto const y = point->y;
    if (y < -margin) {
        return false;
    }
    return x < rect.width + margin && y < rect.height + margin;
}

}

IntrusivePointer<CheckBoxView> create_check_box_view() {
    return IntrusivePointer<CheckBoxView>{new CheckBoxView()};
}

void CheckBoxView::update_size() {
    auto size = button_size;
    if (font != nullptr && !wide_text.empty()) {
        size = text_extent(*this, font.get(), text_offset, size);
        size.width = size.width + integer_scale() * 2;
    }
    place_with_size(size);
}

bool CheckBoxView::mouse_moved(Point const* point) {
    if (!tracking) {
        return true;
    }
    auto const inside = pressed_inside(point, rect);
    if (pressed != inside) {
        pressed = inside;
        invalidate_area(nullptr);
    }
    return true;
}

void RadioButtonView::update_size() {
    auto size = button_size;
    if (font != nullptr && !wide_text.empty()) {
        size = text_extent(*this, font.get(), text_offset, size);
        size.width = size.width + integer_scale() * 2;
    }
    place_with_size(size);
}

bool RadioButtonView::mouse_moved(Point const* point) {
    if (!tracking) {
        return true;
    }
    auto const inside = pressed_inside(point, rect);
    if (pressed != inside) {
        pressed = inside;
        invalidate_area(nullptr);
    }
    return true;
}

}
