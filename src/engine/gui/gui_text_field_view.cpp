#include "engine/allege.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_font.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/gui/text_line_list.hpp"
#include "engine/job_state.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace engine::gui {

namespace {

constexpr wchar_t NEWLINE_CHARACTER = L'\n';
constexpr std::int32_t TEXT_PADDING = 3;
constexpr std::int32_t MULTILINE_RIGHT_PADDING = 1;
constexpr std::int32_t VERTICAL_TEXT_PADDING = 2;
constexpr std::int32_t CARET_MARGIN = 4;
constexpr std::size_t MAXIMUM_CURSOR_POSITION = 0x7ffffffd;
constexpr wchar_t PLUS_CHARACTER = L'+';
constexpr wchar_t MINUS_CHARACTER = L'-';
constexpr std::int32_t MAXIMUM_WRAPPED_RESIZE_DEPTH = 2;
constexpr std::size_t MAXIMUM_TEXT_LENGTH = 0x7ffffffd;

bool has_text_field_flag(std::uint32_t flags, TextFieldFlag flag) {
    return (flags & static_cast<std::uint32_t>(flag)) != 0;
}

std::uint32_t with_flag(std::uint32_t flags, TextFieldFlag flag, bool enabled) {
    auto const bit = static_cast<std::uint32_t>(flag);
    return (flags & ~bit) | (enabled ? bit : 0u);
}

bool flag_matches(std::uint32_t flags, TextFieldFlag flag, bool enabled) {
    return has_text_field_flag(flags, flag) == enabled;
}

}

bool TextFieldView::has_flag(TextFieldFlag flag) const {
    return has_text_field_flag(flags, flag);
}

void TextFieldView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    enabled_background_color = background_color;
    skin->find_color("selectioncolor", &selection_color);
    skin->find_color("inactiveselectioncolor", &inactive_selection_color);
    style->find_color("textColor", &text_color);
    style->find_color("disabledTextColor", &disabled_text_color);
    style->find_color("disabledBackgroundColor", &disabled_background_color);
    auto found_font = style->find_font("font");
    font = std::move(found_font);
    style->find_integer("borderWidth", &skin_inset, true);
    auto const enabled = is_enabled();
    set_background_color(enabled ? enabled_background_color : disabled_background_color);
    set_foreground_color(enabled ? text_color : disabled_text_color);
    update_padding();
}

void TextFieldView::update_padding() {
    left_padding = TEXT_PADDING;
    if (search_icon.source != nullptr) {
        left_padding += static_cast<std::int32_t>(scale() * 16.0f + 0.5f);
    }
    right_padding = value_type == TextFieldValueType::multiline ? MULTILINE_RIGHT_PADDING : TEXT_PADDING;
    vertical_padding = VERTICAL_TEXT_PADDING;
    if (!has_text_field_flag(flags, TextFieldFlag::borderless)) {
        left_padding += skin_inset;
        right_padding += skin_inset;
        vertical_padding += skin_inset;
    }
    update_text_size();
}

void TextFieldView::set_shows_search_icon(bool shows) {
    if (shows == (search_icon.source != nullptr)) {
        return;
    }
    if (shows) {
        JobState job;
        auto loaded = load_bitmap(job, FilePath("base:data/icons/search_icon.png"));
        search_icon.set_from_bitmap(loaded.get(), 0, 0);
        search_icon.set_dark_skin_adjustment(2.45f, -1.0f, 1.0f, true);
    } else {
        search_icon.set_from_bitmap(nullptr, 0, 0);
    }
    update_padding();
}

void TextFieldView::set_keeps_value_on_focus_loss(bool keeps_value) {
    flags = with_flag(flags, TextFieldFlag::keeps_value_on_focus_loss, keeps_value);
}

void TextFieldView::remove_rejected_characters(std::wstring& text) {
    if (text.empty()) {
        return;
    }
    for (auto index = text.size(); index-- > 0;) {
        if (value_type == TextFieldValueType::multiline) {
            continue;
        }
        auto const character = static_cast<std::uint32_t>(text[index]);
        auto rejected = character == NEWLINE_CHARACTER || character == L'\r';
        if (value_type == TextFieldValueType::integer) {
            if (character >= '0' && character <= '9') {
                rejected = false;
            } else if (character == MINUS_CHARACTER) {
                rejected = minimum_integer >= 0 ? true : rejected;
            } else if (character == PLUS_CHARACTER) {
                rejected = maximum_integer < 0 ? true : rejected;
            } else {
                rejected = true;
            }
        } else if (value_type == TextFieldValueType::number) {
            auto const accepted = (character >= '0' && character <= '9') || character == PLUS_CHARACTER || character == MINUS_CHARACTER ||
                                  character == 'e' || character == 'E' || character == L'.' ||
                                  character == static_cast<std::uint32_t>(static_cast<std::int32_t>(decimal_point));
            rejected = !accepted;
        }
        if (rejected) {
            text.erase(index, 1);
        }
    }
}

void TextFieldView::wrap_text_lines() {
    std::wstring line;
    std::wstring kept;
    text_lines.count = 0;
    auto const length = std::min(wide_string_value().size(), MAXIMUM_TEXT_LENGTH);
    if (value_type != TextFieldValueType::multiline) {
        text_lines.add_line(wide_string_value());
        return;
    }
    auto wraps = false;
    auto limit = 0.0f;
    if (has_text_field_flag(flags, TextFieldFlag::automatic_wrapping) && font != nullptr) {
        Rect visible;
        auto const width = visible_rect(&visible) ? visible.width : 0;
        wraps = width > 0;
        limit = static_cast<float>(width);
    }
    auto const padding = static_cast<float>(right_padding + left_padding);
    line.clear();
    for (std::size_t index = 0; index < length; ++index) {
        auto const character = wide_string_value()[index];
        line.push_back(character);
        if (character == NEWLINE_CHARACTER) {
            text_lines.add_line(line);
            line.clear();
            continue;
        }
        if (!wraps) {
            continue;
        }
        auto const width = text_width(line.data(), 0, line.size());
        if (!(width + padding > limit)) {
            continue;
        }
        auto const size = line.size();
        ASSERT(size != 0);
        auto keep = static_cast<std::int32_t>(size) - 1;
        if (keep > 0) {
            for (auto probe = static_cast<std::int32_t>(size) - 2; probe >= 0; --probe) {
                if (static_cast<std::uint32_t>(line[probe]) <= 0x20) {
                    keep = probe + 1;
                    break;
                }
            }
        }
        ASSERT(keep >= 0 && static_cast<std::size_t>(keep) <= size);
        if (keep != 0) {
            kept = line;
            kept.resize(static_cast<std::size_t>(keep));
            text_lines.add_line(kept);
            line.erase(0, static_cast<std::size_t>(keep));
            continue;
        }
        if (index + 1 < length && wide_string_value()[index + 1] == NEWLINE_CHARACTER) {
            continue;
        }
        text_lines.add_line(line);
        line.clear();
    }
    if (!line.empty()) {
        text_lines.add_line(line);
    }
}

void TextFieldView::refresh_text() {
    auto& text = wide_string_value_for_writing();
    remove_rejected_characters(text);
    wrap_text_lines();
    auto const length = static_cast<std::int32_t>(std::min(wide_string_value().size(), MAXIMUM_CURSOR_POSITION));
    if (cursor_position < 0 || static_cast<std::uint32_t>(cursor_position) > static_cast<std::uint32_t>(length)) {
        set_cursor_position(static_cast<std::int32_t>(std::min(wide_string_value().size(), MAXIMUM_CURSOR_POSITION)));
    }
    selection_anchor = 0;
    selecting = false;
    update_text_size();
    scroll_to_caret();
    if (value_type == TextFieldValueType::multiline) {
        auto line_start = cursor_position < 0 ? cursor_position : 0;
        for (auto index = static_cast<std::uint32_t>(cursor_position); static_cast<std::int32_t>(index) >= 1; --index) {
            if (wide_string_value()[index - 1] == NEWLINE_CHARACTER) {
                line_start = static_cast<std::int32_t>(index);
                break;
            }
        }
        cursor_column = cursor_position - line_start;
    } else {
        cursor_column = cursor_position;
    }
    fire_event(ViewEvent::string_value_changed, 0, Variant{}, Variant{});
    invalidate_area(nullptr);
}

bool TextFieldView::accepts_focus() {
    if (has_text_field_flag(flags, TextFieldFlag::display_only)) {
        return false;
    }
    return is_enabled();
}

bool TextFieldView::can_cut() const {
    if (!selecting || selection_anchor == cursor_position) {
        return false;
    }
    return !has_text_field_flag(flags, TextFieldFlag::read_only);
}

bool TextFieldView::can_paste() const {
    if (has_text_field_flag(flags, TextFieldFlag::read_only)) {
        return false;
    }
    return System::clipboard_text(nullptr);
}

bool TextFieldView::can_select_all() const {
    return !has_text_field_flag(flags, TextFieldFlag::display_only);
}

void TextFieldView::set_right_aligned(bool right_aligned) {
    if (flag_matches(flags, TextFieldFlag::right_aligned, right_aligned)) {
        return;
    }
    flags = with_flag(flags, TextFieldFlag::right_aligned, right_aligned);
    scroll_to_caret();
    invalidate_area(nullptr);
}

void TextFieldView::set_automatic_wrapping(bool automatic_wrapping) {
    if (flag_matches(flags, TextFieldFlag::automatic_wrapping, automatic_wrapping)) {
        return;
    }
    flags = with_flag(flags, TextFieldFlag::automatic_wrapping, automatic_wrapping);
    update_text_size();
    scroll_to_caret();
    invalidate_area(nullptr);
}

void TextFieldView::set_focus_impossible(bool focus_impossible) {
    if (flag_matches(flags, TextFieldFlag::display_only, focus_impossible)) {
        return;
    }
    flags = with_flag(flags, TextFieldFlag::display_only, focus_impossible);
    if (focus_impossible) {
        if (has_focus()) {
            set_focused(false);
        }
        return;
    }
    if (!selecting) {
        return;
    }
    selecting = false;
    invalidate_area(nullptr);
}

void TextFieldView::set_border_visible(bool border_visible) {
    if (flag_matches(flags, TextFieldFlag::borderless, !border_visible)) {
        return;
    }
    flags = with_flag(flags, TextFieldFlag::borderless, !border_visible);
    update_padding();
    invalidate_area(nullptr);
}

void TextFieldView::size_changed(Size const* size) {
    ++resize_depth;
    View::size_changed(size);
    if (value_type == TextFieldValueType::multiline && has_text_field_flag(flags, TextFieldFlag::automatic_wrapping) &&
        resize_depth <= MAXIMUM_WRAPPED_RESIZE_DEPTH) {
        wrap_text_lines();
        update_text_size();
    }
    scroll_to_caret();
    --resize_depth;
}

void TextFieldView::update_text_size() {
    auto* const text_font = font.get();
    if (text_font == nullptr) {
        return;
    }
    if (value_type != TextFieldValueType::multiline) {
        auto text_pixels = 0;
        if (text_lines.count >= 1) {
            auto const& line = text_lines.lines[0];
            text_pixels = static_cast<std::int32_t>(std::ceil(text_width(line.data(), 0, line.size())));
        }
        auto const width = left_padding + text_pixels + right_padding;
        auto const padding = static_cast<float>(vertical_padding * 2);
        auto const height = static_cast<std::int32_t>(text_font->height() + padding);
        set_preferred_size(width, height);
        return;
    }
    auto lines = text_lines.count;
    auto widest = 0.0f;
    for (std::int64_t index = 0; index < lines; ++index) {
        auto const& line = text_line_at(index);
        auto const size = line.size();
        auto const ends_with_newline = size != 0 && line[size - 1] == NEWLINE_CHARACTER;
        auto const measured = text_width(line.data(), 0, size - (ends_with_newline ? 1 : 0));
        widest = measured > widest ? measured : widest;
        if (ends_with_newline && index == lines - 1) {
            ++lines;
            break;
        }
    }
    auto const extra_lines = lines - 1;
    auto total_height = 0.0f;
    if (extra_lines <= 0) {
        total_height = text_font->height();
    } else {
        auto const spacing = static_cast<float>(extra_lines * static_cast<std::int32_t>(std::ceil(text_font->line_spacing())));
        total_height = text_font->height() + spacing;
    }
    auto const height = static_cast<std::int32_t>(total_height);
    auto const width = left_padding + static_cast<std::int32_t>(std::ceil(widest)) + right_padding;
    set_preferred_size(width, height + vertical_padding * 2);
}

bool TextFieldView::caret_line_column(std::int32_t* line, std::int32_t* column, bool lines_end_at_wraps) {
    *line = 0;
    *column = 0;
    auto const cursor = cursor_position;
    auto const length = static_cast<std::int32_t>(std::min(wide_string_value().size(), MAXIMUM_TEXT_LENGTH));
    auto const position = cursor > 0 ? std::min(cursor, length) : 0;
    auto const count = text_lines.count;
    std::int32_t start = 0;
    for (std::int64_t index = 0; index < count; ++index) {
        auto const& text_line = text_line_at(index);
        auto const size = static_cast<std::int32_t>(text_line.size());
        auto const end = start + size;
        if (position >= start && position < end) {
            *column += position - start;
            break;
        }
        auto const ends_with_newline = size >= 1 && text_line[static_cast<std::uint32_t>(size - 1)] == NEWLINE_CHARACTER;
        auto const continues = index != count - 1 || position != end || ends_with_newline;
        auto const breaks = lines_end_at_wraps || ends_with_newline;
        if (continues && breaks) {
            *column = 0;
            *line += 1;
        } else {
            *column += size;
        }
        start = end;
    }
    return has_focus();
}

void TextFieldView::scroll_to_caret() {
    if (value_type != TextFieldValueType::multiline) {
        auto const available = rect.width - (left_padding + right_padding);
        auto* const text_font = font.get();
        if (text_font == nullptr || available < 1) {
            return;
        }
        auto text_pixels = 0;
        if (text_lines.count >= 1) {
            auto const& text_line = text_lines.lines[0];
            auto const size = static_cast<std::int32_t>(text_line.size());
            auto const column = cursor_position > 0 ? std::min(cursor_position, size) : 0;
            auto const caret = text_font->text_width(text_line.data(), static_cast<std::size_t>(static_cast<std::int64_t>(column)));
            text_pixels = static_cast<std::int32_t>(std::ceil(font->text_width(text_line.data(), text_line.size())));
            if (available < text_pixels) {
                auto const caret_pixels = static_cast<std::int32_t>(std::ceil(caret));
                auto offset = scroll_offset;
                auto caret_screen = offset + caret_pixels;
                if (available < caret_screen) {
                    offset = offset + available - caret_screen;
                    scroll_offset = offset;
                    caret_screen = offset + caret_pixels;
                }
                if (caret_screen < 0) {
                    offset = -caret_pixels;
                    scroll_offset = offset;
                }
                if (offset >= 0 || available <= offset + text_pixels) {
                    return;
                }
                scroll_offset = std::min(offset + available - (offset + text_pixels), 0);
                return;
            }
        }
        scroll_offset = has_text_field_flag(flags, TextFieldFlag::right_aligned) ? available - text_pixels : 0;
        return;
    }
    if (font == nullptr || !has_focus()) {
        return;
    }
    std::int32_t column = 0;
    std::int32_t line = 0;
    auto const line_height = font->height();
    scroll_offset = 0;
    caret_line_column(&line, &column, true);
    auto caret_x = 0;
    if (line >= 0 && line < text_lines.count && column >= 0) {
        auto const& text_line = text_lines.lines[line];
        auto const length = static_cast<std::size_t>(static_cast<std::uint32_t>(column));
        if (length <= text_line.size()) {
            caret_x = static_cast<std::int32_t>(font->text_width(text_line.data(), length));
        }
    }
    auto const left = left_padding;
    auto const top_padding = vertical_padding;
    auto const spacing = font->line_spacing();
    Rect visible;
    if (!visible_rect(&visible)) {
        return;
    }
    auto const caret_height = static_cast<std::int32_t>(line_height + 1.0f);
    auto const caret_top = line * static_cast<std::int32_t>(std::ceil(spacing)) + top_padding;
    auto const caret_left = left + caret_x;
    auto const left_overflow = caret_left - visible.x - CARET_MARGIN;
    auto const right_overflow = caret_left - (visible.x + visible.width) + CARET_MARGIN;
    auto const top_overflow = caret_top - visible.y - 1;
    auto const bottom_overflow = caret_top + caret_height - (visible.y + visible.height);
    if (left_overflow >= 0 && right_overflow <= 0 && top_overflow >= 0 && bottom_overflow < 1) {
        return;
    }
    Point scroll;
    if (!parent_scroll_position(&scroll)) {
        return;
    }
    if (left_overflow < 0) {
        scroll.x += left_overflow;
    } else if (right_overflow >= 1) {
        scroll.x += right_overflow;
    }
    if (top_overflow < 0 || bottom_overflow >= 1) {
        scroll.y += top_overflow < 0 ? top_overflow : bottom_overflow;
    }
    scroll_parent_to(&scroll);
}

}
