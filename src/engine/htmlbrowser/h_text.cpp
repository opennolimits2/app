#include "engine/htmlbrowser/h_text.hpp"
#include "engine/scalar_math.hpp"

#include "engine/gui/font.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_window_draw.hpp"
#include "engine/htmlbrowser/h_rounding.hpp"
#include "engine/wide_text.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace engine::htmlbrowser {

namespace {

constexpr std::uint32_t MAXIMUM_TEXT_LENGTH = 0x7ffffffe;
constexpr wchar_t SPACE = L' ';
constexpr std::uint32_t WORD_BREAK_TABLE_FIRST = 0x22;
constexpr std::uint32_t WORD_BREAK_CHARACTERS[] = {
    '"', '%', '\'', '(', ')', '*', '+', ',', '-', '.', '/', ':', ';', '<', '=', '>', '?', '[', '\\', ']', '^', '{', '}',
};

float line_width(gui::Font const& font, std::wstring const& line) {
    return font.text_width(line.c_str(), line.size());
}

}

void HText::draw_text(gui::Graphics* graphics, gui::Font const& font, bool underlined, gui::Rect const& area, std::wstring const& content) {
    graphics->draw_wide_text(area.x, area.y, gui::LabelAlignment::start, gui::LabelAlignment::start, content.c_str(), content.size());
    if (!underlined) {
        return;
    }
    gui::Rect const underline = {
        .x = area.x,
        .y = area.y + static_cast<std::int32_t>(std::floor(font.ascent())),
        .width = static_cast<std::int32_t>(std::ceil(line_width(font, content))),
        .height = std::max(1, static_cast<std::int32_t>(std::ceil(font.size() / 16.0f))),
    };
    graphics->fill_rect(&underline);
}

std::int32_t HText::limited_length(std::wstring const& content) {
    return static_cast<std::int32_t>(std::min<std::size_t>(content.size(), MAXIMUM_TEXT_LENGTH));
}

std::int32_t HText::clamped_index(std::int32_t index, std::int32_t length) {
    return index > 0 ? std::min(index, length) : 0;
}

bool HText::is_word_break(std::uint32_t character) {
    auto const offset = character - WORD_BREAK_TABLE_FIRST;
    if (offset <= 0x7du - WORD_BREAK_TABLE_FIRST) {
        return std::ranges::find(WORD_BREAK_CHARACTERS, character) != std::end(WORD_BREAK_CHARACTERS);
    }
    return character <= 0x20u;
}

HText::HText(char const* utf8_text, HVisibleStyle* text_style) : style(IntrusivePointer<HVisibleStyle>::retained(text_style)) {
    assign_wide_from_utf8(text, utf8_text);
}

HText::HText(std::wstring const& content, HVisibleStyle* text_style) : text(content), style(IntrusivePointer<HVisibleStyle>::retained(text_style)) {}

HText::~HText() = default;

void HText::layout_words(std::int32_t wraps_lines, std::int32_t maximum_width, std::int32_t overflow_width, std::int32_t margin,
                         std::vector<std::wstring>* lines, bool* overflowed, bool* ends_with_space) {
    lines->clear();
    lines->reserve(text.size() / 2 + 1);
    std::wstring word;
    auto trailing_space = false;
    for (auto const* character = text.c_str(); *character != 0; ++character) {
        auto const code = static_cast<std::uint32_t>(*character);
        if (code <= 0x20u) {
            if (!word.empty()) {
                lines->push_back(word);
                word.clear();
            }
            trailing_space = true;
            continue;
        }
        if (*character == 0xad) {
            continue;
        }
        word.push_back(*character == 0xa0 ? SPACE : *character);
        trailing_space = false;
    }
    if (!word.empty()) {
        lines->push_back(word);
    }
    if (overflowed != nullptr) {
        *overflowed = false;
    }
    if (ends_with_space != nullptr) {
        *ends_with_space = trailing_space;
    }
    if (wraps_lines == 0 || lines->empty()) {
        return;
    }
    auto& font = *style->font;
    auto const first_extent = ceiling_to_integer(line_width(font, lines->front())) + margin;
    auto effective_width = first_extent <= maximum_width ? maximum_width : overflow_width;
    if (overflowed != nullptr && first_extent > maximum_width) {
        *overflowed = true;
    }
    auto const height = font.height();
    auto const count = lines->size();
    if (count < 2) {
        return;
    }
    auto limit = static_cast<std::uint64_t>(static_cast<std::int64_t>(effective_width));
    auto const continuation_limit = static_cast<std::uint64_t>(static_cast<std::int64_t>(overflow_width));
    auto const characters_per_line =
        floor_to_unsigned(static_cast<float>(limit) / (height * 0.38f));
    std::size_t output = 0;
    std::size_t start = 0;
    while (start < count) {
        if (start + 1 == count) {
            if (output != start) {
                (*lines)[output] = (*lines)[start];
            }
            ++output;
            break;
        }
        auto const remaining = count - start;
        std::size_t words = 1;
        std::uint64_t total = (*lines)[start].size();
        while (words < remaining) {
            total += (*lines)[start + words].size() + 1;
            if (total > characters_per_line) {
                break;
            }
            ++words;
        }
        std::wstring joined = (*lines)[start];
        for (std::size_t index = 1; index < words; ++index) {
            joined.push_back(SPACE);
            joined += (*lines)[start + index];
        }
        auto const joined_width = ceiling_to_unsigned(line_width(font, joined));
        if (limit >= joined_width) {
            if (remaining > words && limit > joined_width) {
                while (true) {
                    auto const& next = (*lines)[start + words];
                    joined.push_back(SPACE);
                    joined += next;
                    auto const extended_width = ceiling_to_unsigned(line_width(font, joined));
                    if (limit < extended_width) {
                        joined.resize(joined.size() - (next.size() + 1));
                        break;
                    }
                    ++words;
                    if (limit == extended_width || remaining <= words) {
                        break;
                    }
                }
            }
        } else {
            while (words >= 2) {
                joined.resize(joined.size() - ((*lines)[start + words - 1].size() + 1));
                --words;
                if (!(limit < ceiling_to_unsigned(line_width(font, joined)))) {
                    break;
                }
            }
        }
        (*lines)[output] = joined;
        ++output;
        start += words;
        limit = continuation_limit;
    }
    if (output < lines->size()) {
        lines->resize(output);
    }
}

void HText::paint(gui::Graphics* graphics) {
    if (style == nullptr) {
        return;
    }
    auto const& content = text;
    auto const length = content.size();
    if (length == 0) {
        return;
    }
    auto* const font = style->font.get();
    graphics->set_font(font);
    auto color = style->text_color;
    if (is_link) {
        color = !visited ? style->link_color : style->visited_link_color;
    }
    graphics->set_color(color);
    auto const underlined = style->key.underline;
    draw_text(graphics, *font, underlined, rect, content);
    if (selection_start == -1 || selection_end == -1) {
        return;
    }
    auto first = selection_start;
    auto last = selection_end;
    if (first > last) {
        selection_start = last;
        selection_end = first;
        std::swap(first, last);
    }
    auto const integer_length = static_cast<std::int32_t>(length);
    auto const covered_first = clamped_index(first, integer_length);
    auto const covered_last = clamped_index(last, integer_length);
    if (covered_first >= covered_last) {
        return;
    }
    graphics->set_color(style->text_color);
    auto const first_width = truncated_to_int32(font->text_width(content.c_str(), static_cast<std::size_t>(covered_first)));
    auto const last_width = truncated_to_int32(font->text_width(content.c_str(), static_cast<std::size_t>(covered_last)));
    auto const selection_height = truncated_to_int32(font->height());
    gui::Rect const selection = {
        .x = rect.x + first_width,
        .y = rect.y,
        .width = last_width - first_width,
        .height = selection_height,
    };
    graphics->push_clip(&selection, false);
    graphics->fill_rect(&selection);
    graphics->set_color(style->selection_text_color);
    draw_text(graphics, *font, underlined, rect, content);
    graphics->pop_clip();
}

std::int32_t HText::natural_width() {
    if (natural_width_cached) {
        return cached_natural_width;
    }
    std::int32_t width = 0;
    if (style != nullptr && style->font != nullptr) {
        std::vector<std::wstring> words;
        layout_words(0, 0, 0, 0, &words, nullptr, nullptr);
        for (auto const& word : words) {
            width = std::max(width, ceiling_to_integer(line_width(*style->font, word)));
        }
    }
    cached_natural_width = width;
    natural_width_cached = true;
    return width;
}

bool HText::intersects(gui::Rect const* area) {
    return rect.intersects(*area);
}

std::int32_t HText::character_index_at(gui::Point const* point) {
    auto const offset_x = point->x - rect.x;
    if (offset_x < 0 || rect.y > point->y || rect.x + rect.width <= point->x ||
        rect.y + rect.height <= point->y) {
        return -1;
    }
    auto const& content = text;
    auto const length = content.size();
    if (length == 0 || style == nullptr || rect.width <= offset_x) {
        return -1;
    }
    auto const& font = *style->font;
    std::int32_t result = 0;
    std::int32_t best = -1;
    for (std::size_t index = 0; index <= length; ++index) {
        auto const difference = std::abs(truncated_to_int32(font.text_width(content.c_str(), index)) - offset_x);
        if (best != -1 && difference >= best) {
            if (difference > best) {
                return result;
            }
            continue;
        }
        if (index < MAXIMUM_TEXT_LENGTH) {
            result = static_cast<std::int32_t>(index);
        }
        best = difference;
    }
    return result;
}

std::int32_t HText::closest_start_index(gui::Point const* point, gui::Point* best) {
    auto const above = rect.y - point->y;
    if (above <= 0) {
        if (point->y >= rect.y + rect.height || point->x >= rect.x) {
            return -1;
        }
    }
    auto const distance = above > 0 ? above : 0;
    auto const offset = rect.x - (above > 0 ? 0 : point->x);
    if (best->y == -1 || distance < best->y || (distance == best->y && offset < best->x)) {
        best->x = offset;
        best->y = distance;
        return 0;
    }
    return -1;
}

std::int32_t HText::closest_end_index(gui::Point const* point, gui::Point* best) {
    auto const below = point->y - (rect.y + rect.height);
    auto const right = rect.x + rect.width;
    if (below < 0) {
        if (point->y < rect.y || point->x < right) {
            return -1;
        }
    }
    auto const distance = below > 0 ? below : 0;
    auto const offset = (below > 0 ? 0 : point->x) - right;
    if (best->y == -1 || distance < best->y || (distance == best->y && offset < best->x)) {
        best->x = offset;
        best->y = distance;
        return static_cast<std::int32_t>(std::min<std::size_t>(text.size(), MAXIMUM_TEXT_LENGTH));
    }
    return -1;
}

bool HText::clear_selection() {
    auto changed = selection_start != -1;
    selection_start = -1;
    if (selection_end != -1) {
        selection_end = -1;
        changed = true;
    }
    return changed;
}

bool HText::update_selection(TextRange const* range, SelectionPhase* state, std::string* selected_text) {
    auto const previous_start = selection_start;
    auto const previous_end = selection_end;
    selection_start = -1;
    selection_end = -1;
    if (*state == SelectionPhase::finished) {
        return previous_start != -1 || previous_end != -1;
    }
    std::wstring accumulated;
    assign_wide_from_utf8(accumulated, selected_text->c_str());
    auto const& content = text;
    auto const length = limited_length(content);
    auto* const self = this;
    auto const starts_here = range->start_element.get() == self;
    auto const ends_here = range->end_element.get() == self;
    if (starts_here && ends_here) {
        if (*state == SelectionPhase::before) {
            selection_start = std::min(range->end, range->start);
            selection_end = std::max(range->start, range->end);
            *state = SelectionPhase::finished;
        } else if (*state == SelectionPhase::inside) {
            selection_start = 0;
            selection_end = std::min(range->end, range->start);
            *state = SelectionPhase::finished;
        }
    } else if (starts_here || ends_here) {
        auto const boundary = starts_here ? range->start : range->end;
        if (*state == SelectionPhase::inside) {
            selection_start = 0;
            selection_end = boundary;
            *state = SelectionPhase::finished;
        } else if (*state == SelectionPhase::before) {
            selection_start = boundary;
            selection_end = length;
            *state = SelectionPhase::inside;
        }
    } else if (*state == SelectionPhase::inside) {
        selection_start = 0;
        selection_end = length;
    }
    if (selection_start != -1 && selection_end != -1) {
        auto first = clamped_index(selection_start, length);
        auto last = clamped_index(selection_end, length);
        selection_start = first;
        selection_end = last;
        if (first != last) {
            if (first > last) {
                selection_start = last;
                selection_end = first;
                std::swap(first, last);
            }
            if (!accumulated.empty() && static_cast<std::uint32_t>(accumulated.back()) > 0x20u) {
                accumulated.push_back(SPACE);
            }
            accumulated.append(content.substr(static_cast<std::size_t>(first), static_cast<std::size_t>(last - first)));
        }
    }
    *selected_text = utf8_from_wide(accumulated);
    return previous_start != selection_start || previous_end != selection_end;
}

TextRange HText::word_at(std::int32_t index) {
    TextRange result;
    auto const& content = text;
    auto const length = limited_length(content);
    auto const* characters = content.c_str();
    auto const end_limit = index > 0 ? std::min(index, length) : 0;
    std::int32_t start = 0;
    for (auto position = end_limit; position >= 1; --position) {
        if (is_word_break(static_cast<std::uint32_t>(characters[position - 1]))) {
            start = position;
            break;
        }
    }
    auto end = end_limit;
    if (end_limit < length) {
        end = length;
        for (auto position = end_limit; position < length; ++position) {
            if (is_word_break(static_cast<std::uint32_t>(characters[position]))) {
                end = position;
                break;
            }
        }
    }
    if (start < end) {
        result.start_element = IntrusivePointer<HElement>::retained(this);
        result.start = start;
        result.end_element = IntrusivePointer<HElement>::retained(this);
        result.end = end;
    }
    return result;
}

}
