#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/htmlbrowser/h_release.hpp"
#include "engine/htmlbrowser/h_rounding.hpp"
#include "engine/htmlbrowser/h_table.hpp"
#include "engine/ref_object.hpp"
#include "engine/scalar_math.hpp"
#include "engine/htmlbrowser/h_table_cell.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <numeric>
#include <vector>

namespace engine::htmlbrowser {

namespace {

constexpr float PERCENT_DIVISOR = 100.0f;
}

std::int32_t HTable::total_width(std::vector<std::int32_t> const& widths) const {
    auto const count = static_cast<std::int32_t>(checked_count(widths));
    std::int32_t sum = 0;
    if (count != 0) {
        auto const scaled_spacing = scaled(static_cast<float>(spacing));
        auto const base = scaled(static_cast<float>(padding)) * (count * 2) + (scaled_spacing * count + scaled_spacing);
        sum = std::accumulate(widths.begin(), widths.end(), base);
    }
    if (border == 0) {
        return sum;
    }
    return count * 2 * scaled(1.0f) + sum + scaled(static_cast<float>(border)) * 2;
}

HTable::~HTable() = default;

std::int32_t HTable::spanning_width(std::int32_t column, std::int32_t available) const {
    bool found = false;
    std::int32_t best = 0;
    for (auto const* part : {header.get(), footer.get(), body.get()}) {
        if (part == nullptr) {
            continue;
        }
        for (auto const& child : part->children) {
            auto const* cell = as_cell(child.get());
            if (!cell->width_is_percent && !cell->width_is_fixed) {
                continue;
            }
            if (cell->column > column) {
                continue;
            }
            if (cell->column + cell->column_span <= column) {
                continue;
            }
            auto const width = cell->width_is_percent
                                   ? truncated_to_int32(static_cast<float>(cell->percent_width) / PERCENT_DIVISOR * static_cast<float>(available))
                                   : scaled(static_cast<float>(cell->fixed_width));
            auto const share = std::max(width / cell->column_span, 1);
            if (share > best || !found) {
                best = share;
                found = true;
            }
        }
    }
    return found ? best : available;
}

void HTable::column_widths(std::vector<std::int32_t>& result, std::int32_t available) const {
    result.clear();
    std::vector<std::int32_t> part_widths;
    for (auto const* part : {header.get(), footer.get(), body.get()}) {
        if (part == nullptr) {
            continue;
        }
        part->column_widths(part_widths);
        for (std::size_t index = 0; index < part_widths.size(); ++index) {
            if (index < result.size()) {
                result[index] = std::max(result[index], part_widths[index]);
                continue;
            }
            result.push_back(part_widths[index]);
        }
    }
    if (available < 1) {
        return;
    }
    auto target = available;
    if (width_is_fixed) {
        target = scaled(static_cast<float>(fixed_width));
    } else if (width_is_percent) {
        target = truncated_to_int32(static_cast<float>(percent_width) / PERCENT_DIVISOR * static_cast<float>(target));
    }
    auto const count = checked_count(result);
    if (count == 0) {
        return;
    }
    auto total = total_width(result);
    std::vector<std::int32_t> targets(count, 0);
    for (std::size_t index = 0; index < count; ++index) {
        auto const original = result[index];
        targets[index] = std::max(spanning_width(static_cast<std::int32_t>(index), target), original);
    }
    bool changed = true;
    while (changed && total < target) {
        changed = false;
        for (std::size_t index = 0; index < count; ++index) {
            if (result[index] >= targets[index]) {
                continue;
            }
            result[index] += 1;
            total = total_width(result);
            changed = true;
            if (total == target) {
                break;
            }
        }
    }
}

std::int32_t HTable::natural_width() {
    std::vector<std::int32_t> widths;
    column_widths(widths, 0);
    auto const total = total_width(widths);
    if (widths.empty() || !width_is_fixed) {
        return total;
    }
    return std::max(total, scaled(static_cast<float>(fixed_width)));
}

void HTable::paint(gui::Graphics* graphics) {
    auto const& element = rect;
    auto const* image = background.get();
    if (image != nullptr && image->size.width != 0 && image->size.height != 0) {
        auto const previous = graphics->set_blend_mode(background_has_alpha ? gui::BlendMode::alpha_blend : gui::BlendMode::copy);
        gui::Rect const clip = {.x = element.x, .y = element.y, .width = element.width + element.x, .height = element.height + element.y};
        graphics->push_clip(&clip, false);
        if (element.height >= 1 && element.width >= 1) {
            for (std::int32_t offset_y = 0; offset_y < element.height; offset_y += image->size.height) {
                for (std::int32_t offset_x = 0; offset_x < element.width; offset_x += image->size.width) {
                    graphics->draw_bitmap(element.x + offset_x, element.y + offset_y, image);
                }
            }
        }
        graphics->pop_clip();
        graphics->set_blend_mode(previous);
    }
    if (border == 0) {
        return;
    }
    auto const thickness = scaled(static_cast<float>(border));
    graphics->set_color(0xffb2b2b2u);
    for (std::int32_t index = 0; index < thickness; ++index) {
        graphics->draw_line(element.x, element.y + index, element.x + element.width + (-1 - index), element.y + index);
        graphics->draw_line(element.x + index, element.y, element.x + index, element.y + element.height + (-1 - index));
    }
    graphics->set_color(0xff595959u);
    graphics->draw_line(element.x, element.y + element.height - 1, element.x + thickness, element.y + element.height + ~thickness);
    graphics->draw_line(element.x + element.width - 1, element.y, element.x + element.width - 1 - thickness, element.y + thickness);
    graphics->set_color(0xff000000u);
    for (std::int32_t index = 1; index <= thickness; ++index) {
        graphics->draw_line(element.x + index, element.y + element.height - index, element.x + element.width, element.y + element.height - index);
        graphics->draw_line(element.x + element.width - index, element.y + index, element.x + element.width - index, element.y + element.height);
    }
}

HTablePart* HTable::create_table_part() const {
    auto* part = new HTablePart();
    part->padding = padding;
    part->spacing = spacing;
    part->last_row = -1;
    return part;
}

}
