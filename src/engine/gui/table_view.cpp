#include "engine/gui/table_view.hpp"

#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/selection_gui_rect_element_object.hpp"

#include <cstddef>
#include <cstdint>
#include <ranges>
#include <utility>
#include <vector>

namespace engine::gui {
char const* TableView::HeadingElement::skin_class_name() const {
    return "tableHeading";
}

void TableView::size_changed(Size const* size) {
    View::size_changed(size);
    layout();
}

void TableView::set_column_title(std::int32_t column, char const* title) {
    if (column < 0) {
        return;
    }
    if (static_cast<std::size_t>(column) >= headings.size()) {
        return;
    }
    headings[static_cast<std::size_t>(column)]->set_text(title);
    layout();
}

void TableView::child_preferred_size_changed(View* child) {
    View::child_preferred_size_changed(child);
    layout();
}

TableView::TableView() {
    spacing = integer_scale();
    selection.reset(new SelectionGUIRectElementObject());
    apply_current_skin();
}

void TableView::clear() {
    auto const count = static_cast<std::int64_t>(rows.size()) * static_cast<std::int64_t>(column_widths.size());
    for (std::int64_t index = 0; index < count; ++index) {
        if (auto* cell = cells[index].get(); cell != nullptr) {
            this->remove_child_view(cell);
        }
    }
    cells.clear();
    rows.clear();
    column_widths.clear();
    headings.clear();
    layout();
}

TableView::~TableView() {
    clear();
}

void TableView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    auto found = style->find_font("headingFont");
    heading_font = std::move(found);
    style->find_insets("headingInsets", &heading_insets, true);
    style->find_insets("itemInsets", &item_insets, true);
    style->find_color("lineColor", &line_color);
    style->find_color("remainFillColor", &remain_fill_color);
    for (auto const& heading : headings) {
        heading->set_skin_style_name(skin_style_name);
    }
    layout();
}

void TableView::layout() {
    if (laying_out) {
        return;
    }
    laying_out = true;
    heading_height = 0;
    total_width = 0;
    total_height = 0;
    auto const row_count = static_cast<std::int32_t>(rows.size());
    auto const column_count = static_cast<std::int32_t>(column_widths.size());
    auto const cell_at = [&](std::int32_t row, std::int32_t column) { return cells[static_cast<std::int32_t>(row * column_count + column)].get(); };
    for (std::int32_t column = 0; column < column_count; ++column) {
        auto width = minimum_column_width;
        if (shows_headings) {
            std::int32_t heading_width = 0;
            if (heading_font != nullptr) {
                auto const& text = headings[column]->wide_text;
                heading_width = static_cast<std::int32_t>(heading_font->text_width(text.data(), text.size()));
            }
            auto const needed = heading_insets.left + heading_width + heading_insets.right;
            width = needed > width ? needed : width;
        }
        for (std::int32_t row = 0; row < row_count; ++row) {
            auto* cell = cell_at(row, column);
            if (cell == nullptr) {
                continue;
            }
            auto const needed = item_insets.left + cell->preferred_size.width + item_insets.right;
            width = needed > width ? needed : width;
        }
        column_widths[column] = width;
        total_width = total_width + width;
        total_width = spacing + total_width;
    }
    if (shows_headings) {
        std::int32_t text_height = heading_height;
        if (heading_font != nullptr) {
            text_height = static_cast<std::int32_t>(heading_font->height() + static_cast<float>(heading_height));
        }
        heading_height = heading_insets.top + heading_insets.bottom + text_height;
        total_height = total_height + heading_height;
        if (row_count != 0) {
            total_height = spacing + total_height;
        }
    }
    auto rows_laid_out = false;
    if (row_count > 0) {
        for (std::int32_t row = 0; row < row_count; ++row) {
            auto height = minimum_row_height;
            for (std::int32_t column = 0; column < column_count; ++column) {
                auto* cell = cell_at(row, column);
                if (cell == nullptr) {
                    continue;
                }
                auto const needed = item_insets.top + item_insets.bottom + cell->preferred_size.height;
                height = needed > height ? needed : height;
            }
            rows[row].height = height;
            total_height = total_height + height;
            if (row < row_count - 1) {
                total_height = spacing + total_height;
            }
        }
        rows_laid_out = true;
    }
    set_preferred_size(total_width, total_height);
    if (fills_remaining_width && column_count != 0 && total_width < rect.width) {
        auto const target = (rect.width - spacing * (column_count - 1)) / column_count;
        std::int32_t index = 0;
        auto second_pass = false;
        auto grew = false;
        while (total_width < rect.width) {
            auto& width = column_widths[index];
            if (width < target || second_pass) {
                ++width;
                total_width = total_width + 1;
                second_pass = false;
                if (total_width == rect.width) {
                    break;
                }
                grew = true;
                ++index;
                if (index == column_count) {
                    index = 0;
                    grew = false;
                }
                continue;
            }
            ++index;
            if (index != column_count) {
                continue;
            }
            second_pass = !grew;
            index = 0;
            grew = false;
        }
    }
    if (rows_laid_out && column_count >= 1) {
        std::int32_t top = 0;
        if (shows_headings) {
            top = heading_height;
            if (row_count != 0) {
                top = spacing + top;
            }
        }
        for (std::int32_t row = 0; row < row_count; ++row) {
            std::int32_t left = 0;
            for (std::int32_t column = 0; column < column_count; ++column) {
                if (auto* cell = cell_at(row, column); cell != nullptr) {
                    Rect const area = {
                        .x = item_insets.left + left,
                        .y = item_insets.top + top,
                        .width = column_widths[column] - (item_insets.left + item_insets.right),
                        .height = rows[row].height - (item_insets.top + item_insets.bottom),
                    };
                    cell->set_rect(&area);
                }
                left = column_widths[column] + left;
                left = left + spacing;
            }
            top = rows[row].height + top;
            top = top + spacing;
        }
    }
    laying_out = false;
}

void TableView::set_show_headings(bool show) {
    if (shows_headings == show) {
        return;
    }
    shows_headings = show;
    layout();
}

void TableView::set_minimum_column_width(std::int32_t width) {
    if (minimum_column_width == width) {
        return;
    }
    minimum_column_width = width;
    layout();
}

void TableView::set_minimum_row_height(std::int32_t height) {
    if (minimum_row_height == height) {
        return;
    }
    minimum_row_height = height;
    layout();
}

void TableView::set_cell(View* cell, std::int32_t column, std::int32_t row) {
    auto const index = static_cast<std::int32_t>(static_cast<std::int32_t>(column_widths.size()) * row + column);
    auto const held_cell = IntrusivePointer<View>::retained(cell);
    if (cells[index] != nullptr) {
        this->remove_child_view(cells[index].get());
    }
    cells[index] = held_cell;
    {
        auto const attached = IntrusivePointer<View>::retained(cell);
        this->add_child_view(&attached);
    }
    layout();
}

void TableView::set_row_count(std::int32_t count) {
    auto const old_rows = static_cast<std::int32_t>(rows.size());
    auto const columns = static_cast<std::int32_t>(column_widths.size());
    if (old_rows < count && columns >= 1) {
        std::vector<IntrusivePointer<View>> grown(static_cast<std::size_t>(static_cast<std::int64_t>(count) * columns));
        if (!cells.empty()) {
            for (std::int32_t row = 0; row < old_rows; ++row) {
                for (std::int32_t column = 0; column < columns; ++column) {
                    auto const index = static_cast<std::size_t>(row) * columns + column;
                    grown[index] = cells[index];
                }
            }
        }
        std::swap(this->cells, grown);
    } else if (old_rows > count && columns >= 1) {
        std::vector<IntrusivePointer<View>> shrunk(static_cast<std::size_t>(static_cast<std::int64_t>(count) * columns));
        for (std::int32_t row = 0; row < old_rows; ++row) {
            for (std::int32_t column = 0; column < columns; ++column) {
                auto const index = static_cast<std::size_t>(row) * columns + column;
                if (row < count) {
                    shrunk[index] = cells[index];
                } else {
                    discard_removed_cell(cells, index);
                }
            }
        }
        std::swap(this->cells, shrunk);
    }
    if (old_rows == count) {
        return;
    }
    rows.resize(static_cast<std::size_t>(count));
    layout();
}

void TableView::set_column_count(std::int32_t count) {
    auto const old_columns = static_cast<std::int32_t>(column_widths.size());
    auto const row_count = static_cast<std::int32_t>(rows.size());
    if (old_columns < count && row_count >= 1) {
        std::vector<IntrusivePointer<View>> grown(static_cast<std::size_t>(static_cast<std::int64_t>(count) * row_count));
        if (!cells.empty()) {
            for (std::int32_t row = 0; row < row_count; ++row) {
                for (std::int32_t column = 0; column < old_columns; ++column) {
                    grown[static_cast<std::size_t>(row) * count + column] = cells[static_cast<std::size_t>(row) * old_columns + column];
                }
            }
        }
        std::swap(this->cells, grown);
    } else if (old_columns > count && row_count >= 1) {
        std::vector<IntrusivePointer<View>> shrunk(static_cast<std::size_t>(static_cast<std::int64_t>(count) * row_count));
        for (std::int32_t row = 0; row < row_count; ++row) {
            for (std::int32_t column = 0; column < old_columns; ++column) {
                auto const old_index = static_cast<std::size_t>(row) * old_columns + column;
                if (column < count) {
                    shrunk[static_cast<std::size_t>(row) * count + column] = cells[old_index];
                } else {
                    discard_removed_cell(cells, old_index);
                }
            }
        }
        std::swap(this->cells, shrunk);
    }
    if (old_columns == count) {
        return;
    }
    column_widths.resize(static_cast<std::size_t>(count));
    auto const wanted = static_cast<std::size_t>(count);
    while (headings.size() < wanted) {
        IntrusivePointer<HeadingElement> heading(new HeadingElement());
        heading->apply_current_skin();
        headings.emplace_back(std::move(heading));
    }
    while (headings.size() > wanted) {
        headings.pop_back();
    }
    layout();
}

void TableView::fire_selection_changed() {
    Variant first;
    Variant second;
    fire_event(ViewEvent::table_selection_changed, -1, first, second);
}

std::int32_t TableView::selected_row() const {
    for (std::size_t index = 0; index < rows.size(); ++index) {
        if (rows[index].selected) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

void TableView::set_multiple_selection(bool enabled) {
    if (multiple_selection == enabled) {
        return;
    }
    multiple_selection = enabled;
    if (enabled) {
        return;
    }
    for (auto& row : rows) {
        row.selected = false;
    }
}

bool TableView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) {
    if (button != MouseButton::left) {
        return false;
    }
    if (!multiple_selection || !down) {
        return false;
    }
    auto y = point->y;
    if (shows_headings) {
        y = y - (heading_height + spacing);
    }
    auto x = point->x;
    auto const row_count = static_cast<std::int32_t>(rows.size());
    auto const column_count = static_cast<std::int32_t>(column_widths.size());
    std::int32_t row_index = 0;
    auto row_valid = false;
    if (row_count >= 1) {
        row_valid = true;
        for (;;) {
            if (y < 0) {
                return false;
            }
            auto const height = rows[row_index].height;
            if (y < height) {
                break;
            }
            y = y - (height + spacing);
            ++row_index;
            row_valid = row_index < row_count;
            if (row_index == row_count) {
                break;
            }
        }
    }
    if (column_count < 1) {
        return false;
    }
    std::int32_t column_index = 0;
    auto column_valid = true;
    for (;;) {
        if (x < 0) {
            return false;
        }
        auto const width = column_widths[column_index];
        if (x < width) {
            break;
        }
        x = x - spacing;
        x = x - width;
        ++column_index;
        column_valid = column_index < column_count;
        if (column_index == column_count) {
            break;
        }
    }
    if (!(row_valid && column_valid)) {
        return false;
    }
    if (row_index < 0 || row_count <= row_index) {
        return false;
    }
    auto const modifier = *modifiers;
    auto& row = rows[row_index];
    auto const was_selected = row.selected;
    if (!has_flag(modifier, KeyModifier::command) && !was_selected) {
        for (std::int32_t index = 0; index < row_count; ++index) {
            rows[index].selected = index == row_index;
        }
    } else {
        if (!has_flag(modifier, KeyModifier::command)) {
            return true;
        }
        if (!was_selected) {
            return true;
        }
        row.selected = false;
    }
    invalidate_area(nullptr);
    fire_selection_changed();
    return true;
}

void TableView::paint(Graphics* graphics) {
    graphics->set_color(background_color);
    Rect const background = {.x = 0, .y = 0, .width = total_width, .height = total_height};
    graphics->fill_rect(&background);
    auto const column_count = static_cast<std::int32_t>(column_widths.size());
    if (column_count >= 1 && (line_color >> 24u) != 0) {
        auto const row_count = static_cast<std::int32_t>(rows.size());
        auto const first_row_top = shows_headings ? spacing + heading_height : 0;
        if (multiple_selection && row_count >= 1) {
            GUIRectElementObject* selection_element = selection.get();
            for (std::int32_t row = 0; row < row_count; ++row) {
                if (!rows[row].selected) {
                    continue;
                }
                auto top = first_row_top;
                for (std::int32_t previous = 0; previous < row; ++previous) {
                    top = spacing + top + rows[previous].height;
                }
                selection_element->rect.x = 0;
                selection_element->rect.y = top;
                selection_element->rect.width = total_width;
                selection_element->rect.height = rows[row].height;
                selection_element->paint(graphics);
            }
        }
        graphics->set_color(line_color);
        auto const line_top = static_cast<float>(first_row_top);
        std::int32_t left = 0;
        for (std::int32_t column = 0; column < column_count; ++column) {
            auto const edge = column_widths[column] + left;
            auto const edge_position = static_cast<float>(edge);
            graphics->draw_antialiased_line(edge_position, line_top, edge_position, static_cast<float>(total_height));
            left = spacing + edge;
        }
        auto line_y = shows_headings && row_count != 0 ? heading_height + spacing : 0;
        for (std::int32_t row = 0; row < row_count - 1; ++row) {
            auto const edge = rows[row].height + line_y;
            auto const edge_position = static_cast<float>(edge);
            graphics->draw_antialiased_line(0.0f, edge_position, static_cast<float>(total_width), edge_position);
            line_y = spacing + edge;
        }
    }
    if (total_width < rect.width || total_height < rect.height) {
        auto const fill_color = remain_fill_color;
        if ((fill_color >> 24u) != 0) {
            graphics->set_color(fill_color);
            auto const missing_width = rect.width - total_width;
            auto const missing_height = rect.height - total_height;
            if (missing_width > 0) {
                Rect const right = {.x = total_width, .y = 0, .width = missing_width, .height = total_height};
                graphics->fill_rect(&right);
            }
            if (missing_height > 0) {
                Rect const bottom = {.x = 0, .y = total_height, .width = rect.width, .height = missing_height};
                graphics->fill_rect(&bottom);
                if (missing_width > 0) {
                    Rect const corner = {.x = total_width, .y = total_height, .width = missing_width, .height = missing_height};
                    graphics->fill_rect(&corner);
                }
            }
        }
    }
    if (shows_headings && column_count >= 1) {
        std::int32_t left = 0;
        for (std::int32_t column = 0; column < column_count; ++column) {
            auto* heading = static_cast<GUIRectElementObject*>(headings[column].get());
            heading->rect.x = left;
            heading->rect.y = 0;
            heading->rect.width = spacing + column_widths[column];
            heading->rect.height = spacing + heading_height;
            heading->paint(graphics);
            left = heading->rect.width + left;
        }
    }
}

char const* TableView::skin_class_name() const {
    return "tableView";
}

TableView* TableView::as_table_view() {
    return this;
}
}
