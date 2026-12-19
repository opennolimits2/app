#include "engine/gui/grid_view.hpp"

#include "engine/gui/gui_classes.hpp"

#include <cstdint>

namespace engine::gui {
GridView::GridView() {
    apply_current_skin();
}

bool GridView::add_child_view(IntrusivePointer<View> const* child) {
    auto added = false;
    {
        auto const copy = IntrusivePointer<View>::retained(child->get());
        added = View::add_child_view(&copy);
    }
    if (!added) {
        return false;
    }
    child->get()->set_attachment({.left = true, .right = true, .top = true, .bottom = true});
    layout();
    return true;
}

bool GridView::remove_child_view(View* child) {
    auto const removed = View::remove_child_view(child);
    if (removed) {
        layout();
    }
    return removed;
}

void GridView::layout() {
    auto const count = static_cast<std::int32_t>(child_views.size());
    auto const columns = column_count;
    auto const full_rows = count / columns;
    auto const partial_row = count - full_rows * columns != 0 ? 1 : 0;
    auto const row_total = full_rows + partial_row;
    auto const rows = row_total != 0 ? row_total : 1;
    if (count < 1) {
        return;
    }
    auto const cell_width = rect.width / columns;
    auto const cell_height = rect.height / rows;
    auto const last_row = rows - 1;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const child = child_view_at(index);
        auto const current_columns = column_count;
        auto const row = index / current_columns;
        auto const column = index - current_columns * row;
        auto width = cell_width;
        if (column == current_columns - 1) {
            width += rect.width % current_columns;
        }
        auto height = cell_height;
        if (row == last_row) {
            height += rect.height % rows;
        }
        Rect const cell = {.x = column * cell_width, .y = row * cell_height, .width = width, .height = height};
        child->set_rect(&cell);
    }
}

void GridView::set_column_count(std::int32_t columns) {
    auto const count = columns > 1 ? columns : 1;
    if (count == column_count) {
        return;
    }
    column_count = count;
    layout();
}

void GridView::size_changed(Size const* size) {
    View::size_changed(size);
    layout();
}

char const* GridView::skin_class_name() const {
    return "gridView";
}

GridView* GridView::as_grid_view() {
    return this;
}
}
