#include "engine/gui/border_view.hpp"

#include "engine/bitmap.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material_shader.hpp"

#include <cstdint>

namespace engine::gui {
IntrusivePointer<View> BorderView::clone() {
    auto created = create_border_view();
    auto* border = created.release_ownership();
    IntrusivePointer<View> result{border};
    copy_properties(border);
    border->set_border_type(border_type);
    return result;
}

BorderView::BorderView() {
    foreground_color = 0xff000000;
    apply_current_skin();
}

void BorderView::set_content_size(std::int32_t width, std::int32_t height) {
    Rect const area = {
        .x = rect.x,
        .y = rect.y,
        .width = width + insets.left + insets.right,
        .height = height + insets.top + insets.bottom,
    };
    set_rect(&area);
}

void BorderView::set_border_type(BorderType type) {
    if (border_type == type) {
        return;
    }
    border_type = type;
    apply_current_skin();
    invalidate_area(nullptr);
}

bool BorderView::add_child_view(IntrusivePointer<View> const* child) {
    auto reference = *child;
    auto const accepted = View::add_child_view(&reference);
    reference.reset();
    if (!accepted) {
        return accepted;
    }
    Attachment attachment{.left = true, .right = true, .top = true, .bottom = true};
    child->get()->set_attachment(attachment);
    return accepted;
}

char const* BorderView::skin_class_name() const {
    switch (border_type) {
    case BorderType::normal_with_title:
        return "borderWithTitle";
    case BorderType::small:
        return "smallBorder";
    case BorderType::small_with_title:
        return "smallBorderWithTitle";
    default:
        return "border";
    }
}

BorderView* BorderView::as_border_view() {
    return this;
}

void BorderView::child_preferred_size_changed(View* child) {
    View::child_preferred_size_changed(child);
    set_preferred_size(child->preferred_size.width + insets.left + insets.right, child->preferred_size.height + insets.top + insets.bottom);
}
}
