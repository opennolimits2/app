#include "engine/gui/label_view.hpp"

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material_shader.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>

namespace engine::gui {
bool LabelView::open_link(LabelView*, std::string const& link) {
    return open_url(link.c_str());
}

IntrusivePointer<View> LabelView::clone() {
    auto created = create_label_view();
    auto* label = created.release_ownership();
    IntrusivePointer<View> result{label};
    copy_properties(label);
    label->horizontal_alignment = horizontal_alignment;
    label->invalidate_area(nullptr);
    label->vertical_alignment = vertical_alignment;
    label->invalidate_area(nullptr);
    return result;
}

LabelView::LabelView() {
    apply_current_skin();
}

LabelView::LabelView(char const* initial_text) {
    set_text(initial_text);
    apply_current_skin();
}

LabelView::LabelView(std::string const& initial_text) {
    set_text_string(initial_text);
    apply_current_skin();
}

LabelView::~LabelView() = default;

char const* LabelView::skin_class_name() const {
    return "labelView";
}

LabelView* LabelView::as_label_view() {
    return this;
}

std::int32_t LabelView::text_width() const {
    if (font == nullptr) {
        return 0;
    }
    if (wide_text.empty()) {
        return 0;
    }
    return static_cast<std::int32_t>(std::ceil(font->text_width(wide_text.data(), wide_text.size())));
}

std::int32_t LabelView::text_height() const {
    if (font == nullptr) {
        return 0;
    }
    if (wide_text.empty()) {
        return 0;
    }
    return static_cast<std::int32_t>(std::ceil(font->height()));
}

void LabelView::set_link(std::string const& new_link, LinkCallback callback) {
    link_callback = callback;
    if (link == new_link) {
        return;
    }
    link = new_link;
    invalidate_area(nullptr);
}

void LabelView::set_font_object(Font* new_font) {
    if (font.get() == new_font) {
        return;
    }
    font = IntrusivePointer<Font>::retained(new_font);
    text_changed();
}

void LabelView::set_font(char const* name) {
    if (name != nullptr) {
        font_name.assign(name);
    }
    if (font_name.empty()) {
        set_font_object(default_font.get());
        return;
    }
    auto const found = skin_font(skin(), font_name.c_str(), false, 0);
    set_font_object(found.get() != nullptr ? found.get() : default_font.get());
}

void LabelView::apply_skin_style(Skin* applied, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(applied, skin_class, style);
    auto const previous = IntrusivePointer<Font>::retained(default_font.get());
    default_font = style->find_font("font");
    set_font_object(default_font.get());
}

void LabelView::paint(Graphics* graphics) {
    if (font == nullptr) {
        return;
    }
    graphics->set_font(font.get());
    draw_skin(graphics, nullptr);
    if (link.empty()) {
        return;
    }
    graphics->set_color(foreground_color);
    auto const thickness = static_cast<std::int32_t>(std::floor(scale()));
    auto const y = rect.height - thickness;
    graphics->draw_thick_line(0, y, rect.width, y, thickness);
}

bool LabelView::mouse_cursor(Point const*, IntrusivePointer<SystemCursor>* cursor) {
    IntrusivePointer<SystemCursor> created;
    if (!link.empty()) {
        created = SystemCursor::for_type(SystemCursorType::pointing_hand);
    }
    *cursor = std::move(created);
    return true;
}

bool LabelView::mouse_button(MouseButton button, bool state, Point const* point, KeyModifier const*) {
    if (point->x < 0 || point->y >= rect.height || point->y < 0 || point->x >= rect.width) {
        return false;
    }
    if (link.empty() || button != MouseButton::left || !state || link_callback == nullptr) {
        return false;
    }
    return link_callback(this, link);
}

void LabelView::set_horizontal_alignment(LabelAlignment alignment) {
    horizontal_alignment = alignment;
    invalidate_area(nullptr);
}

void LabelView::set_vertical_alignment(LabelAlignment alignment) {
    vertical_alignment = alignment;
    invalidate_area(nullptr);
}

bool LabelView::highlights_on_hover() const {
    return hover_highlight;
}

bool LabelView::mouse_moved(Point const*) {
    if (!link.empty()) {
        return true;
    }
    return hover_highlight;
}

void LabelView::set_rect(Rect const* requested) {
    Rect placed;
    auto const& preferred = preferred_size;
    switch (horizontal_alignment) {
    case LabelAlignment::end:
        placed.x = requested->width + requested->x - preferred.width;
        placed.width = preferred.width;
        break;
    case LabelAlignment::fill:
        placed.x = requested->x;
        placed.width = requested->width;
        break;
    default:
        placed.x = requested->x;
        placed.width = preferred.width;
        break;
    }
    switch (vertical_alignment) {
    case LabelAlignment::end:
        placed.y = requested->height + requested->y - preferred.height;
        placed.height = preferred.height;
        break;
    case LabelAlignment::fill:
        placed.y = requested->y;
        placed.height = requested->height;
        break;
    default:
        placed.y = requested->y;
        placed.height = preferred.height;
        break;
    }
    View::set_rect(&placed);
}

void LabelView::text_changed() {
    auto const width = text_width();
    auto const height = text_height();
    set_preferred_size(width, height);
    set_rect(&rect);
}
}
