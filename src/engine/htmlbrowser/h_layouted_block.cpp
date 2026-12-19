#include "engine/htmlbrowser/h_layouted_block.hpp"

#include "engine/allege.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/htmlbrowser/h_anchor.hpp"
#include "engine/htmlbrowser/h_br.hpp"
#include "engine/htmlbrowser/h_hr.hpp"
#include "engine/htmlbrowser/h_image.hpp"
#include "engine/htmlbrowser/h_li.hpp"
#include "engine/htmlbrowser/h_list.hpp"
#include "engine/htmlbrowser/h_p.hpp"
#include "engine/htmlbrowser/h_release.hpp"
#include "engine/htmlbrowser/h_rounding.hpp"
#include "engine/htmlbrowser/h_table.hpp"
#include "engine/htmlbrowser/h_table_part.hpp"
#include "engine/htmlbrowser/h_text.hpp"
#include "engine/htmlbrowser/h_visible_style.hpp"
#include "engine/htmlbrowser/h_visible_style_key.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/scalar_math.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

namespace engine::htmlbrowser {

gui::Point HLayoutedBlock::local_point(gui::Point const& point) const {
    return {.x = point.x - rect.x, .y = point.y - rect.y};
}

HLayoutedBlock::~HLayoutedBlock() = default;

bool HLayoutedBlock::find_anchor(std::string const& anchor_name, std::int32_t* x, std::int32_t* y) {
    for (auto const& element : elements) {
        if (element->find_anchor(anchor_name, x, y)) {
            return true;
        }
    }
    for (auto const& block : blocks) {
        if (block->find_anchor(anchor_name, x, y)) {
            *x += block->rect.x;
            *y += block->rect.y;
            return true;
        }
    }
    return false;
}

void HLayoutedBlock::paint(gui::Graphics* graphics) {
    gui::Point const origin = {.x = rect.x, .y = rect.y};
    graphics->push_translation(&origin);
    for (auto const& element : elements) {
        element->paint(graphics);
    }
    for (auto const& block : blocks) {
        block->paint(graphics);
    }
    graphics->pop_translation();
}

void HLayoutedBlock::collect_placements(std::vector<ElementPlacement>* placements, gui::Point const* offset) {
    for (auto const& element : elements) {
        placements->push_back({
            .element = element.get(),
            .position = {.x = offset->x + rect.x + element->rect.x, .y = offset->y + rect.y + element->rect.y},
        });
    }
    for (auto const& block : blocks) {
        gui::Point const nested_offset = {.x = rect.x + offset->x, .y = rect.y + offset->y};
        block->collect_placements(placements, &nested_offset);
    }
}

IntrusivePointer<HElement> HLayoutedBlock::find_link_at(gui::Point const* point) {
    auto const local = local_point(*point);
    for (auto const& element : elements) {
        if (!element->is_link || element->rect.x > local.x || element->rect.y > local.y ||
            element->rect.x + element->rect.width <= local.x || element->rect.y + element->rect.height <= local.y) {
            continue;
        }
        return element;
    }
    for (auto const& block : blocks) {
        auto found = block->find_link_at(&local);
        if (found.get() != nullptr) {
            return found;
        }
    }
    return {};
}

bool HLayoutedBlock::any_element_intersects(gui::Rect const* area) {
    gui::Rect const local = {.x = area->x - rect.x, .y = area->y - rect.y, .width = area->width, .height = area->height};
    for (auto const& element : elements) {
        if (element->intersects(&local)) {
            return true;
        }
    }
    for (auto const& block : blocks) {
        if (block->any_element_intersects(&local)) {
            return true;
        }
    }
    return false;
}

bool HLayoutedBlock::clear_selection() {
    std::uint32_t changed = 0;
    for (auto const& element : elements) {
        changed |= element->clear_selection() ? 1u : 0u;
    }
    for (auto const& block : blocks) {
        changed |= block->clear_selection() ? 1u : 0u;
    }
    return changed != 0;
}

ElementPosition HLayoutedBlock::character_position_at(gui::Point const* point) {
    ElementPosition result;
    auto const local = local_point(*point);
    if (local.x < 0 || local.y < 0) {
        return result;
    }
    for (auto const& element : elements) {
        auto const index = element->character_index_at(&local);
        if (index == -1) {
            continue;
        }
        result.position = index;
        result.element = element;
        return result;
    }
    for (auto const& block : blocks) {
        auto found = block->character_position_at(&local);
        result.element = std::move(found.element);
        result.position = found.position;
        if (result.element.get() != nullptr) {
            return result;
        }
    }
    return result;
}

void HLayoutedBlock::closest_start_position(gui::Point const* point, gui::Point* best, ElementPosition* result) {
    auto const local = local_point(*point);
    for (auto const& element : elements) {
        auto const index = element->closest_start_index(&local, best);
        if (index != -1) {
            result->assign_closest(element, index);
        }
    }
    for (auto const& block : blocks) {
        block->closest_start_position(&local, best, result);
    }
}

void HLayoutedBlock::closest_end_position(gui::Point const* point, gui::Point* best, ElementPosition* result) {
    auto const local = local_point(*point);
    for (auto const& element : elements) {
        auto const index = element->closest_end_index(&local, best);
        if (index != -1) {
            result->assign_closest(element, index);
        }
    }
    for (auto const& block : blocks) {
        block->closest_end_position(&local, best, result);
    }
}

std::int32_t HLayoutedBlock::link_count() const {
    std::int32_t count = 0;
    for (auto const& element : elements) {
        count += element->is_link ? 1 : 0;
    }
    for (auto const& block : blocks) {
        count += block->link_count();
    }
    return count;
}

void HLayoutedBlock::align_elements_to_bottom() {
    std::int32_t tallest = 0;
    for (auto const& element : elements) {
        tallest = std::max(tallest, element->rect.height);
    }
    for (auto const& element : elements) {
        auto const spare = tallest - element->rect.height;
        if (spare > 0) {
            element->rect.y += spare;
        }
    }
}

void HLayoutedBlock::center_elements(std::int32_t width) {
    if (elements.size() == 0) {
        return;
    }
    auto leftmost = elements[0]->rect.x;
    auto rightmost = elements[0]->rect.x + elements[0]->rect.width;
    for (auto const& element : elements) {
        leftmost = std::min(leftmost, element->rect.x);
        rightmost = std::max(rightmost, element->rect.x + element->rect.width);
    }
    auto const margin = (width - rightmost + leftmost) / 2 - leftmost;
    if (margin < 1) {
        return;
    }
    for (auto const& element : elements) {
        if (element->centered) {
            element->rect.x += margin;
        }
    }
}

namespace {
constexpr float LIST_MARKER_SCALE = 7.0f;

constexpr float LIST_GAP_SCALE = 8.0f;

constexpr std::int32_t LIST_MARGIN = 12;

constexpr float LIST_MINIMUM_ITEM_HEIGHT_SCALE = 12.0f;

constexpr float RULE_OFFSET_SCALE = 10.0f;

constexpr float RULE_THICKNESS_SCALE = 2.0f;

bool is_blank(std::wstring const& content) {
    return std::ranges::all_of(content, [](wchar_t character) { return static_cast<std::uint32_t>(character) <= 0x20; });
}

struct Flow {
    HLayoutedBlock* owner = nullptr;
    HVisibleStyle* style = nullptr;
    HBrowser* browser = nullptr;
    std::int32_t width = 0;
    gui::Size* result = nullptr;
    std::vector<std::wstring> lines;
    IntrusivePointer<HLayoutedBlock> line;
    std::int32_t cursor_x = 0;
    std::int32_t cursor_y = 0;
    std::int32_t line_height = 0;
    std::int32_t leading = 0;
    std::int32_t pending_space = 0;
    bool ends_with_space = false;

    IntrusivePointer<HLayoutedBlock> new_block(std::vector<IntrusivePointer<HLayoutedBlock>>& into) const {
        IntrusivePointer<HLayoutedBlock> block(new HLayoutedBlock());
        into.push_back(block);
        return block;
    }

    void finish_line() {
        if (line == nullptr) {
            return;
        }
        line->align_elements_to_bottom();
        line->center_elements(width);
        line.reset();
    }

    void grow_result(std::int32_t reached_width, std::int32_t reached_height) const {
        result->width = std::max(result->width, reached_width);
        result->height = std::max(result->height, reached_height);
    }

    void add_text(HText& source);
    void add_anchor(HAnchor& anchor);
    void add_break(HBr& line_break);
    void add_paragraph(HP& paragraph);
    void add_rule(HHr& rule);
    void add_image(HImage& image);
    void add_list(HList& list);
    void add_table(HTable& table);
};

void Flow::add_text(HText& source) {
    auto const& content = source.text;
    if (is_blank(content)) {
        ends_with_space = true;
        pending_space = source.style->space_width;
        return;
    }
    std::int32_t leading_space = 0;
    auto available = std::max(width - cursor_x, 0);
    if (ends_with_space) {
        leading_space = pending_space;
        available = std::max(available - pending_space, 0);
    } else if (static_cast<std::uint32_t>(content.front()) <= 0x20) {
        pending_space = source.style->space_width;
        leading_space = pending_space;
        available = std::max(available - pending_space, 0);
    }
    bool overflowed = false;
    ends_with_space = false;
    source.layout_words(1, available, width, pending_space, &lines, &overflowed, &ends_with_space);
    auto x = cursor_x + (overflowed ? 0 : leading_space);
    auto height_of_line = line_height;
    for (std::size_t index = 0; index < lines.size(); ++index) {
        auto const& piece_text = lines[index];
        if (index != 0 || overflowed || line == nullptr) {
            cursor_y += height_of_line;
            if (line != nullptr) {
                cursor_y += leading;
            }
            finish_line();
            line = new_block(owner->blocks);
            height_of_line = 0;
            x = 0;
        }
        auto* piece = new HText(piece_text, source.style.get());
        piece->is_link = source.is_link;
        piece->name = source.name;
        piece->centered = source.centered;
        piece->rect.x = x;
        piece->rect.y = cursor_y;
        auto const& font = *piece->style->font;
        piece->rect.width = ceiling_to_integer(font.text_width(piece_text.c_str(), piece_text.size()));
        auto const piece_height = ceiling_to_integer(font.line_spacing());
        piece->rect.height = piece_height;
        auto const line_spacing = font.line_spacing();
        auto const line_scale = piece->style->key.line_scale;
        height_of_line = std::max(piece->rect.height, height_of_line);
        grow_result(piece->rect.x + piece->rect.width, piece->rect.y + piece->rect.height);
        line->elements.emplace_back(piece);
        leading = ceiling_to_integer(line_spacing * line_scale) - piece_height;
        x += piece->rect.width;
    }
    cursor_x = x;
    line_height = height_of_line;
    pending_space = source.style->space_width;
}

void Flow::add_anchor(HAnchor& anchor) {
    anchor.rect.x = cursor_x;
    anchor.rect.y = cursor_y;
    owner->elements.push_back(IntrusivePointer<HElement>::retained(&anchor));
}

void Flow::add_break(HBr& line_break) {
    auto height = line_height;
    if (height == 0) {
        height = ceiling_to_integer(line_break.style->font->line_spacing());
    }
    ends_with_space = false;
    finish_line();
    pending_space = 0;
    cursor_x = 0;
    cursor_y += height;
    result->height = std::max(cursor_y, result->height);
    line_height = 0;
}

void Flow::add_paragraph(HP& paragraph) {
    auto const font_height = paragraph.style->font->height();
    float scaled_height = 0.0f;
    auto const spacing_kind = paragraph.spacing;
    if (spacing_kind >= ParagraphKind::heading_1 && spacing_kind <= ParagraphKind::heading_6) {
        scaled_height = font_height * 0.8f;
    } else if (spacing_kind == ParagraphKind::paragraph) {
        scaled_height = font_height * 0.45f;
    }
    finish_line();
    auto const spacing = rounded_half_away_from_zero(scaled_height);
    auto const block = new_block(owner->blocks);
    auto const block_y = line_height + cursor_y + spacing;
    block->rect.x = 0;
    block->rect.y = block_y;
    gui::Size size;
    block->layout(&paragraph, paragraph.style.get(), browser, width, &size);
    result->width = std::max(result->width, size.width);
    line_height = 0;
    pending_space = 0;
    cursor_x = 0;
    auto const reached = block_y + spacing + size.height;
    ends_with_space = false;
    cursor_y = reached;
    result->height = std::max(reached, result->height);
}

void Flow::add_rule(HHr& rule) {
    auto const top = line_height + cursor_y;
    rule.rect.x = 0;
    rule.rect.y = top + scaled(RULE_OFFSET_SCALE);
    rule.rect.width = width;
    rule.rect.height = scaled(RULE_THICKNESS_SCALE);
    owner->elements.push_back(IntrusivePointer<HElement>::retained(&rule));
    auto const rule_height = rule.rect.height;
    ends_with_space = false;
    finish_line();
    line_height = 0;
    pending_space = 0;
    cursor_x = 0;
    auto const reached = rule.rect.y + rule_height + scaled(RULE_OFFSET_SCALE);
    result->height = std::max(reached, result->height);
    cursor_y = reached;
}

void Flow::add_image(HImage& image) {
    auto const* bitmap = image.image.get();
    if (bitmap == nullptr) {
        return;
    }
    auto const fits = bitmap->size.width + cursor_x <= width;
    if (!fits) {
        finish_line();
    }
    std::int32_t x = cursor_x;
    std::int32_t y = cursor_y;
    std::int32_t height = line_height;
    if (!fits || line == nullptr) {
        line = new_block(owner->blocks);
        x = 0;
        y = line_height + cursor_y;
        height = 0;
    }
    cursor_x = x;
    image.rect.x = x;
    image.rect.y = y;
    cursor_y = y;
    image.rect.width = bitmap->size.width;
    auto const border = scaled(static_cast<float>(!image.is_link ? image.border_width : image.link_border_width)) * 2;
    auto const total_width = border + bitmap->size.width;
    auto const total_height = border + bitmap->size.height;
    image.rect.width = total_width;
    image.rect.height = total_height;
    height = std::max(total_height, height);
    line_height = height;
    line->elements.push_back(IntrusivePointer<HElement>::retained(&image));
    cursor_x += total_width;
    grow_result(image.rect.x + image.rect.width, image.rect.y + image.rect.height);
}

void Flow::add_list(HList& list) {
    auto const nested = list.nested;
    auto const list_top = line_height + cursor_y + (nested ? 0 : LIST_MARGIN);
    finish_line();
    auto const block = new_block(owner->blocks);
    block->rect.x = 0;
    block->rect.y = list_top;
    std::int32_t local_y = 0;
    for (auto const& child : list.children) {
        auto* item = static_cast<HLI*>(child.get());
        auto const item_block = new_block(block->blocks);
        auto indent = scaled(HList::INDENT_SCALE);
        if (item->marker != ListMarker::none) {
            indent += scaled(LIST_MARKER_SCALE);
        }
        indent += scaled(LIST_GAP_SCALE);
        item_block->rect.x = indent;
        item_block->rect.y = local_y;
        gui::Size item_size;
        item_block->layout(item, style, browser, std::max(width - indent, 0), &item_size);
        auto const item_height = std::max(item_size.height, scaled(LIST_MINIMUM_ITEM_HEIGHT_SCALE));
        result->width = std::max(result->width, item_block->rect.x + item_size.width);
        item->rect.x = scaled(HList::INDENT_SCALE);
        item->rect.y = local_y;
        auto const marker_width = item->marker != ListMarker::none ? scaled(LIST_MARKER_SCALE) : 0;
        item->rect.width = item_size.width + scaled(LIST_GAP_SCALE) + marker_width;
        item->rect.height = item_height;
        block->elements.push_back(child);
        auto const line_spacing = style->font->line_spacing();
        auto const line_scale = style->key.line_scale;
        if (item->centered) {
            auto const right = item_block->rect.x + item_size.width;
            if (right < width) {
                item->rect.x += half_toward_zero(width - right);
            }
        }
        local_y = item_height + local_y + ceiling_to_integer(line_spacing * (line_scale + -1.0f));
    }
    auto const reached = local_y + list_top + (nested ? 0 : LIST_MARGIN);
    result->height = std::max(result->height, reached);
    cursor_y = reached;
    line_height = 0;
    cursor_x = 0;
}

void Flow::add_table(HTable& table) {
    finish_line();
    auto const block = new_block(owner->blocks);
    block->rect.x = 0;
    block->rect.y = line_height + cursor_y;
    cursor_y = block->rect.y;
    std::vector<std::int32_t> columns;
    table.column_widths(columns, width);
    auto const table_width = table.total_width(columns);
    auto const border = scaled(static_cast<float>(table.border));
    block->elements.push_back(IntrusivePointer<HElement>::retained(&table));
    std::int32_t body_height = 0;
    if (table.body != nullptr) {
        std::vector<IntrusivePointer<HLayoutedBlock>> cell_blocks;
        table.body->layout(browser, style, border, border, columns, cell_blocks, body_height);
        auto const& cells = table.body->children;
        ASSERT(cells.size() == cell_blocks.size());
        for (std::size_t index = 0; index < cells.size(); ++index) {
            block->elements.push_back(cells[index]);
            block->blocks.push_back(std::move(cell_blocks[index]));
        }
    }
    table.rect.x = 0;
    table.rect.y = 0;
    auto const table_height = body_height + (border << 1);
    table.rect.width = table_width;
    table.rect.height = table_height;
    cursor_y = table_height + cursor_y;
    result->width = std::max(table_width, result->width);
    result->height = std::max(cursor_y, result->height);
    if (table.centered && table.rect.width < width) {
        block->rect.x += half_toward_zero(width - table.rect.width);
    }
    line_height = 0;
    cursor_x = 0;
}
}

void HLayoutedBlock::layout(HBlock* document, HVisibleStyle* style, HBrowser* browser, std::int32_t width, gui::Size* content_size) {
    *content_size = {};
    Flow flow = {.owner = this, .style = style, .browser = browser, .width = width, .result = content_size};
    for (auto const& child : document->children) {
        auto* const element = child.get();
        if (element == nullptr) {
            continue;
        }
        if (auto* text = dynamic_cast<HText*>(element)) {
            flow.add_text(*text);
        } else if (auto* anchor = dynamic_cast<HAnchor*>(element)) {
            flow.add_anchor(*anchor);
        } else if (auto* line_break = dynamic_cast<HBr*>(element)) {
            flow.add_break(*line_break);
        } else if (auto* paragraph = dynamic_cast<HP*>(element)) {
            flow.add_paragraph(*paragraph);
        } else if (auto* rule = dynamic_cast<HHr*>(element)) {
            flow.add_rule(*rule);
        } else if (auto* image = dynamic_cast<HImage*>(element)) {
            flow.add_image(*image);
        } else if (auto* list = dynamic_cast<HList*>(element)) {
            flow.add_list(*list);
        } else if (auto* table = dynamic_cast<HTable*>(element)) {
            flow.add_table(*table);
        }
    }
    flow.finish_line();
}
}
