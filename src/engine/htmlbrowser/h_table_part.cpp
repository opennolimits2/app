#include "engine/htmlbrowser/h_release.hpp"
#include "engine/htmlbrowser/h_rounding.hpp"
#include "engine/htmlbrowser/h_table_cell.hpp"
#include "engine/htmlbrowser/h_table_part.hpp"
#include "engine/ref_object.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <numeric>
#include <vector>

namespace engine::htmlbrowser {

namespace {

HTableCell* cell_at(IntrusivePointer<HElement> const& child) {
    return static_cast<HTableCell*>(child.get());
}

std::int32_t sum_range(std::vector<std::int32_t> const& values, std::int32_t first, std::int32_t count) {
    return std::accumulate(values.begin() + first, values.begin() + first + count, 0);
}

std::int32_t sum_with_spans(std::vector<std::int32_t> const& columns, std::int32_t first, std::int32_t count, std::int32_t box_pair, std::int32_t padding_pair) {
    std::int32_t total = 0;
    for (auto index = first; index < first + count; ++index) {
        total += columns[static_cast<std::size_t>(index)];
        total = box_pair + total;
        total = padding_pair + total;
    }
    return total;
}

std::int32_t reduced_by(std::int32_t value, std::int32_t pair) {
    return value - (value < pair ? 0 : pair);
}

}

HTablePart::~HTablePart() = default;

void HTablePart::column_widths(std::vector<std::int32_t>& result) const {
    std::int32_t columns = 0;
    for (auto const& child : children) {
        auto const* cell = cell_at(child);
        columns = std::max(columns, cell->column_span + cell->column);
    }
    result.assign(static_cast<std::size_t>(std::max(columns, 0)), 0);
    if (columns < 1) {
        return;
    }
    auto const box_pair = scaled(1.0f) * 2;
    for (std::int32_t span = 1; span != columns + 1; ++span) {
        for (auto const& child : children) {
            auto* cell = cell_at(child);
            if (cell->column_span != span) {
                continue;
            }
            auto width = child->natural_width();
            if (cell->has_box) {
                width = reduced_by(width, box_pair);
            }
            if (cell->padding > 0) {
                width = reduced_by(width, scaled(static_cast<float>(cell->padding)) * 2);
            }
            auto const missing = width - sum_range(result, cell->column, span);
            if (missing > 0) {
                result[static_cast<std::size_t>(span - 1 + cell->column)] += missing;
            }
        }
    }
}

std::int32_t HTablePart::natural_width() {
    std::vector<std::int32_t> widths;
    column_widths(widths);
    auto const count = static_cast<std::int32_t>(checked_count(widths));
    if (count == 0) {
        return 0;
    }
    auto const box_pair = scaled(1.0f) * 2;
    auto total = std::accumulate(widths.begin(), widths.end(), 0, [box_pair](std::int32_t sum, std::int32_t width) {
        return sum + box_pair + width;
    });
    if (padding > 0) {
        total += count * scaled(static_cast<float>(padding)) * 2;
    }
    if (spacing > 0) {
        auto const scaled_spacing = scaled(static_cast<float>(spacing));
        total += scaled_spacing * count + scaled_spacing;
    }
    return total;
}

void HTablePart::layout(HBrowser* browser, HVisibleStyle* style, std::int32_t offset_x, std::int32_t offset_y, std::vector<std::int32_t> const& columns,
                        std::vector<IntrusivePointer<HLayoutedBlock>>& cell_blocks, std::int32_t& total_height) {
    total_height = 0;
    cell_blocks.clear();
    auto const cell_count = static_cast<std::size_t>(children.size());
    cell_blocks.resize(cell_count);
    auto const box_edge = scaled(1.0f);
    auto const scaled_padding = scaled(static_cast<float>(padding));
    auto const scaled_spacing = scaled(static_cast<float>(spacing));
    auto const padding_pair = padding > 0 ? scaled_padding * 2 : 0;
    for (std::size_t index = 0; index < cell_count; ++index) {
        auto* cell = cell_at(children[index]);
        auto const box_pair = cell->has_box ? box_edge * 2 : 0;
        auto const column_start = cell->column >= 1 ? sum_with_spans(columns, 0, cell->column, box_pair, padding_pair) : 0;
        auto const span_width = cell->column_span >= 1 ? sum_with_spans(columns, cell->column, cell->column_span, box_pair, padding_pair) : 0;
        auto const spacing_before = scaled_spacing * cell->column + scaled_spacing;
        auto const spacing_inside = cell->column_span - 1 > 0 ? (cell->column_span - 1) * scaled_spacing : 0;
        auto layout_width = spacing_inside + span_width;
        cell->rect.x = column_start + offset_x + spacing_before;
        cell->rect.y = offset_y;
        cell->rect.width = layout_width;
        auto* layouted = new HLayoutedBlock();
        layouted->rect.x = cell->rect.x;
        layouted->rect.y = cell->rect.y;
        if (cell->has_box) {
            layouted->rect.x += box_edge;
            layouted->rect.y += box_edge;
            layout_width -= box_edge * 2;
        }
        if (padding >= 1) {
            layouted->rect.x += scaled_padding;
            layouted->rect.y += scaled_padding;
            layout_width -= scaled_padding * 2;
        }
        gui::Size measured;
        layouted->layout(cell, style, browser, layout_width, &measured);
        auto const cell_height = cell->has_box ? measured.height + box_edge * 2 : measured.height;
        cell->rect.height = cell_height + scaled_padding * 2;
        cell_blocks[index].reset(layouted);
    }
    if (last_row < 0) {
        return;
    }
    std::vector<std::int32_t> heights(static_cast<std::size_t>(last_row) + 1, 0);
    for (std::int32_t span = 1; span != last_row + 2; ++span) {
        for (auto const& child : children) {
            auto* cell = cell_at(child);
            if (cell->row_span != span) {
                continue;
            }
            auto const missing = cell->rect.height - sum_range(heights, cell->row, span);
            if (missing > 0) {
                heights[static_cast<std::size_t>(span - 1 + cell->row)] += missing;
            }
        }
    }
    for (std::size_t index = 0; index < cell_count; ++index) {
        auto* cell = cell_at(children[index]);
        auto const rows_before =
            cell->row >= 1 ? scaled_spacing + sum_range(heights, 0, cell->row) + scaled_spacing * cell->row : scaled_spacing;
        auto const span_heights = cell->row_span >= 1 ? sum_range(heights, cell->row, cell->row_span) : 0;
        auto const span_height = (cell->row_span - 1 > 0 ? (cell->row_span - 1) * scaled_spacing : 0) + span_heights;
        auto const cell_height = cell->rect.height;
        cell->rect.y += rows_before;
        auto* layouted = cell_blocks[index].get();
        auto y = layouted->rect.y + rows_before;
        layouted->rect.y = y;
        auto content_height = cell_height;
        auto content_span = span_height;
        if (cell->has_box) {
            content_height = reduced_by(content_height, box_edge * 2);
            content_span = reduced_by(content_span, box_edge * 2);
        }
        if (cell->padding >= 1) {
            auto const padding_border = scaled(static_cast<float>(cell->padding)) * 2;
            content_height = reduced_by(content_height, padding_border);
            content_span = reduced_by(content_span, padding_border);
        }
        auto const alignment = cell->vertical_alignment;
        if (alignment != VerticalAlignment::top) {
            auto const bottom = y - content_height + content_span;
            auto remainder = content_span - content_height;
            remainder = remainder < 0 ? remainder + 1 : remainder;
            auto const centered = y + (remainder >> 1);
            layouted->rect.y = alignment == VerticalAlignment::bottom ? bottom : centered;
        }
        cell->rect.height = span_height;
    }
    auto sum = total_height;
    for (auto height : heights) {
        sum += height;
    }
    total_height = sum + scaled_spacing * static_cast<std::int32_t>(heights.size()) + scaled_spacing;
}

std::int32_t HTablePart::normalized_extent() {
    auto& cells = children;
    std::int32_t columns = 0;
    for (auto const& candidate : cells) {
        columns = std::max(columns, as_cell(candidate.get())->column + 1);
    }
    auto const rows = last_row + 1;
    for (auto const& candidate : cells) {
        auto* cell = static_cast<HTableCell*>(candidate.get());
        if (cell->column_span + cell->column > columns) {
            cell->column_span = columns - cell->column;
        }
    }
    for (auto const& candidate : cells) {
        auto* cell = static_cast<HTableCell*>(candidate.get());
        if (cell->row_span + cell->row > rows) {
            cell->row_span = rows - cell->row;
        }
    }
    std::int32_t extent = 0;
    for (auto const& candidate : cells) {
        extent = std::max(extent, as_cell(candidate.get())->column_span + as_cell(candidate.get())->column);
    }
    return extent;
}

}
