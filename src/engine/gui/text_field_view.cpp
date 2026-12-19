#include "engine/gui/text_field_view.hpp"

#include "engine/allege.hpp"
#include "engine/application_callback_handler.hpp"
#include "engine/bitmap.hpp"
#include "engine/gui/find_buddy_spin_button_view_iterator.hpp"
#include "engine/gui/focus_border.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_font.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/pop_up_menu.hpp"
#include "engine/gui/pop_up_menu_callback.hpp"
#include "engine/gui/spin_button_view.hpp"
#include "engine/gui/text_line_list.hpp"
#include "engine/gui/view_iterator_callback.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material_shader.hpp"
#include "engine/numeric_locale_scope.hpp"
#include "engine/renderer.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"
#include "engine/wide_text.hpp"

#include <algorithm>
#include <array>
#include <cinttypes>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

namespace engine::gui {
char const* TextFieldView::DrawItem::skin_class_name() const {
    switch (draw_type) {
    case DrawItemType::read_only_border:
        return "textFieldReadOnlyBorder";
    case DrawItemType::background:
        return "textFieldBackground";
    case DrawItemType::border:
        return "textFieldBorder";
    default:
        return "textFieldReadOnlyBackground";
    }
}

std::int32_t TextFieldView::DrawItem::integer_property(char const* name) const {
    if (text_field != nullptr && (std::strcmp(name, "backgroundColor") == 0 || std::strcmp(name, "foregroundColor") == 0)) {
        return text_field->integer_property(name);
    }
    return GUIRectElementObject::integer_property(name);
}

namespace {
constexpr std::size_t MAXIMUM_CURSOR_POSITION = 0x7ffffffe;

constexpr std::array<RendererMessage, 4> TEXT_INPUT_TYPES = {RendererMessage::text_input_multiline, RendererMessage::text_input_plain,
                                                         RendererMessage::text_input_numeric, RendererMessage::text_input_numeric};

constexpr char DECIMAL_DOT = '.';

void add_menu_entry(MenuItemMenu* menu, char const* text, bool enabled, std::function<void()> action) {
    auto const added = menu->add_text_item(text);
    added.item->as_gui_object()->set_enabled(enabled);
    added.item->action = std::move(action);
}

bool is_word_separator(wchar_t character) {
    constexpr std::wstring_view SEPARATORS = L"\"'(),./;[\\]{|}";
    auto const value = static_cast<std::uint32_t>(character);
    return value < 0x21 || SEPARATORS.find(character) != std::wstring_view::npos;
}
}

void TextFieldView::fire_commit_event() {
    fire_event(ViewEvent::edit_committed, 0, Variant{}, Variant{});
}

std::int32_t TextFieldView::line_start() {
    auto start = cursor_position < 0 ? cursor_position : 0;
    for (auto index = static_cast<std::int64_t>(cursor_position); index >= 1; --index) {
        if (wide_string_value()[static_cast<std::size_t>(index - 1)] == L'\n') {
            start = static_cast<std::int32_t>(index);
            break;
        }
    }
    return start;
}

void TextFieldView::refresh_cursor_column() {
    if (value_type != TextFieldValueType::multiline) {
        cursor_column = cursor_position;
        return;
    }
    cursor_column = cursor_position - line_start();
}

void TextFieldView::update(std::int32_t time, float) {
    if (!has_focus() || has_flag(TextFieldFlag::read_only)) {
        return;
    }
    if (static_cast<std::uint32_t>(time - blink_time) < 0x1f5u) {
        return;
    }
    blink_time = time;
    caret_visible = !caret_visible;
    invalidate_area(nullptr);
}

void TextFieldView::commit_value() {
    if (value_type == TextFieldValueType::integer) {
        std::int64_t parsed = 0;
        std::int32_t value = 0;
        if (std::sscanf(string_value().c_str(), "%" SCNd64, &parsed) == 1) {
            value = static_cast<std::int32_t>(
                std::clamp<std::int64_t>(parsed, std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::max()));
        }
        this->set_integer_value(value);
        return;
    }
    if (value_type != TextFieldValueType::number) {
        return;
    }
    std::string formatted;
    {
        NumericLocaleScope const scope;
        engine::format_text(formatted, "%g", value);
    }
    if (string_value() == formatted) {
        return;
    }
    NumericLocaleScope const scope;
    auto text = string_value();
    if (static_cast<char>(decimal_point) != DECIMAL_DOT) {
        if (text.find(decimal_point) == std::string::npos) {
            if (auto const dot = text.find(DECIMAL_DOT); dot != std::string::npos) {
                text[dot] = decimal_point;
            }
        }
        for (auto dot = text.find(DECIMAL_DOT); dot != std::string::npos; dot = text.find(DECIMAL_DOT)) {
            text.erase(dot, 1);
        }
    }
    double parsed = 0.0;
    if (std::sscanf(text.c_str(), "%lf", &parsed) != 1) {
        parsed = 0.0;
    }
    this->set_numeric_value(parsed);
}

void TextFieldView::focus_lost(FocusReason reason) {
    View::focus_lost(reason);
    if (!has_flag(TextFieldFlag::keeps_value_on_focus_loss)) {
        commit_value();
        fire_commit_event();
    }
    if (reason == FocusReason::first_view) {
        return;
    }
    selection_anchor = 0;
    selecting = false;
}

void TextFieldView::focus_gained(FocusReason reason) {
    if (reason == FocusReason::previous_view || reason == FocusReason::next_view) {
        if (value_type == TextFieldValueType::multiline) {
            return;
        }
        selecting = !has_flag(TextFieldFlag::display_only);
        selection_anchor = 0;
        set_cursor_position(static_cast<std::int32_t>(std::min(wide_string_value().size(), MAXIMUM_CURSOR_POSITION)));
        return;
    }
    if (value_type == TextFieldValueType::multiline) {
        return;
    }
    if (has_flag(TextFieldFlag::read_only)) {
        this->select_all();
    }
}

bool TextFieldView::mouse_moved(Point const* point) {
    if (!dragging || font == nullptr) {
        return true;
    }
    set_cursor_position(character_index_at(point));
    selecting = !has_flag(TextFieldFlag::display_only) && cursor_position != selection_anchor;
    scroll_to_caret();
    refresh_cursor_column();
    invalidate_area(nullptr);
    return true;
}

bool TextFieldView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const*) {
    if (button == MouseButton::right) {
        auto const was_pressed = right_button_pressed;
        right_button_pressed = down;
        if (!was_pressed || down) {
            return true;
        }
        if (point->x < 0 || point->y >= rect.height || point->y < 0 || point->x >= rect.width) {
            return true;
        }
        IntrusivePointer<MenuItemMenu> const menu{new MenuItemMenu()};
        add_menu_entry(menu.get(), "Cut", can_cut(), [this] { cut_selection(); });
        add_menu_entry(menu.get(), "Copy", can_copy(), [this] { copy_selection(); });
        add_menu_entry(menu.get(), "Paste", can_paste(), [this] { paste_clipboard(); });
        add_menu_entry(menu.get(), "Select All", can_select_all(), [this] { select_whole_text(); });
        PopUpMenu pop_up(menu.get(), nullptr, {.focused = true});
        pop_up.show(0, nullptr);
        set_focused(true);
        return true;
    }
    if (button != MouseButton::left) {
        return false;
    }
    dragging = down;
    if (!down) {
        return true;
    }
    if (!has_focus()) {
        set_focused(true);
    }
    auto const index = character_index_at(point);
    selection_anchor = 0;
    selecting = false;
    set_cursor_position(index);
    scroll_to_caret();
    if (has_focus() && !has_flag(TextFieldFlag::read_only)) {
        blink_time = static_cast<std::int32_t>(System::milliseconds());
        caret_visible = true;
    }
    invalidate_area(nullptr);
    drag_anchor = cursor_position;
    selection_anchor = cursor_position;
    selecting = false;
    refresh_cursor_column();
    if (has_flag(TextFieldFlag::read_only) || !has_focus()) {
        return true;
    }
    auto const caret = caret_point();
    Point screen;
    view_to_screen(&caret, &screen);
    auto viewport = gui_to_viewport(screen);
    auto const type_offset = static_cast<std::uint32_t>(value_type) - 1u;
    auto const input_type = type_offset > 3 ? RendererMessage::text_input_plain : TEXT_INPUT_TYPES[type_offset];
    renderer_listener()->on_message(input_type, &viewport);
    return true;
}

bool TextFieldView::mouse_wheel(WheelMotion const* motion) {
    if (has_flag(TextFieldFlag::read_only) || !has_focus() || !is_enabled()) {
        return false;
    }
    if (value_type != TextFieldValueType::integer && value_type != TextFieldValueType::number) {
        return false;
    }
    auto const shift_pressed = is_key_pressed(KeyCode::shift);
    auto const shortcut_pressed = is_key_pressed(System::shortcut_modifier_key());
    auto step = 0.0;
    if (motion->delta.y > 0.0f) {
        step = 1.0;
    } else if (motion->delta.y < 0.0f) {
        step = -1.0;
    }
    if (shift_pressed) {
        step *= 10.0;
    } else if (shortcut_pressed && value_type == TextFieldValueType::number) {
        step *= 0.1;
    }
    if (step == 0.0) {
        return false;
    }
    if (value_type == TextFieldValueType::integer) {
        set_integer_value(integer_value() + static_cast<std::int32_t>(step));
        return true;
    }
    set_numeric_value(numeric_value() + step);
    return true;
}

bool TextFieldView::mouse_double_click(MouseButton, Point const*) {
    auto const enabled = is_enabled();
    if (!enabled) {
        return false;
    }
    auto const& text = wide_string_value();
    auto const length = static_cast<std::int32_t>(text.size());
    auto const anchor = drag_anchor;
    if (anchor < 0 || anchor > length) {
        return enabled;
    }
    auto begin = std::int32_t{0};
    for (auto index = anchor; index > 0; --index) {
        if (is_word_separator(text[static_cast<std::size_t>(index - 1)])) {
            begin = index;
            break;
        }
    }
    auto end = anchor;
    if (anchor < length) {
        end = length;
        for (auto index = anchor; index < length; ++index) {
            if (is_word_separator(text[static_cast<std::size_t>(index)])) {
                end = index;
                break;
            }
        }
    }
    if (begin == end) {
        return enabled;
    }
    selecting = !has_flag(TextFieldFlag::display_only);
    selection_anchor = begin;
    set_cursor_position(end);
    invalidate_area(nullptr);
    return enabled;
}

bool TextFieldView::select_whole_text() {
    if (!has_flag(TextFieldFlag::display_only)) {
        selection_anchor = 0;
        set_cursor_position(static_cast<std::int32_t>(wide_string_value().size()));
        selecting = cursor_position > 0;
        invalidate_area(nullptr);
    }
    return selecting;
}

void TextFieldView::select_all() {
    if (!this->can_select_all()) {
        return;
    }
    if (has_flag(TextFieldFlag::display_only)) {
        return;
    }
    selection_anchor = 0;
    set_cursor_position(static_cast<std::int32_t>(wide_string_value().size()));
    selecting = cursor_position > 0;
    invalidate_area(nullptr);
}

bool TextFieldView::set_string_value(char const* text) {
    auto& current = string_value();
    auto changed = false;
    std::size_t length = 0;
    for (; *text != '\0'; ++text) {
        if (*text == '\r') {
            continue;
        }
        if (length == current.size()) {
            string_value_for_writing().push_back(*text);
            changed = true;
        } else if (current[length] != *text) {
            string_value_for_writing()[length] = *text;
            changed = true;
        }
        ++length;
    }
    if (current.size() <= length) {
        return changed;
    }
    ASSERT(&current == &string_value_for_writing());
    string_value_for_writing().erase(length, current.size() - length);
    return true;
}

void TextFieldView::string_value_changed() {
    auto const length = wide_string_value().size();
    if (length == known_text_length) {
        set_cursor_position(static_cast<std::int32_t>(length));
        refresh_text();
    } else {
        known_text_length = length;
        set_cursor_position(static_cast<std::int32_t>(length));
        selection_anchor = 0;
        selecting = false;
        refresh_text();
    }
    if (!has_focus() || value_type == TextFieldValueType::multiline || !has_flag(TextFieldFlag::read_only)) {
        return;
    }
    this->select_all();
}

namespace {
constexpr double SATURATED_MINIMUM = -2147483648.0;

constexpr double SATURATED_MAXIMUM = 2147483647.0;

constexpr std::size_t MAXIMUM_TEXT_LENGTH = 0x7ffffffd;

constexpr std::size_t MAXIMUM_INSERTED_LENGTH = 0x7ffffffe;

constexpr std::size_t STRING_SIZE_LIMIT_SHIFT = 31;

constexpr wchar_t NEWLINE_CHARACTER = L'\n';

constexpr std::uint32_t DIGIT_ZERO = 0x30;

constexpr std::uint32_t DIGIT_COUNT = 10;

constexpr std::uint32_t MINUS_CHARACTER = 0x2d;

constexpr std::uint32_t PLUS_CHARACTER = 0x2b;

constexpr std::uint32_t EXPONENT_CASE_MASK = 0xffffffdf;

struct SelectionBounds {
    std::int32_t start = 0;
    std::int32_t count = 0;
};

SelectionBounds selection_bounds(std::int32_t anchor, std::int32_t cursor) {
    return anchor < cursor ? SelectionBounds{.start = anchor, .count = cursor - anchor} : SelectionBounds{.start = cursor, .count = anchor - cursor};
}
}

void TextFieldView::update_selecting_after_move(bool extend) {
    if (!extend || has_flag(TextFieldFlag::display_only)) {
        selecting = false;
        return;
    }
    selecting = cursor_position != selection_anchor;
}

void TextFieldView::insert_character(wchar_t character) {
    if (selecting) {
        auto const anchor = selection_anchor;
        auto const difference = anchor - cursor_position;
        if (difference != 0) {
            auto start = cursor_position;
            auto count = difference;
            if (difference < 0) {
                count = cursor_position - anchor;
                set_cursor_position(anchor);
                start = anchor;
            }
            wide_string_value_for_writing().erase(static_cast<std::size_t>(start), static_cast<std::size_t>(count));
            selecting = false;
        }
    }
    wide_string_value_for_writing().insert(static_cast<std::size_t>(cursor_position), 1, character);
    if (wide_string_value().size() >> STRING_SIZE_LIMIT_SHIFT != 0) {
        engine::throw_runtime_exception("String too long");
    }
    set_cursor_position(cursor_position + 1);
    refresh_text();
}

void TextFieldView::move_left(bool extend) {
    if (extend && !selecting) {
        selection_anchor = cursor_position;
    }
    if (cursor_position - 1 >= 0) {
        set_cursor_position(cursor_position - 1);
    }
    update_selecting_after_move(extend);
    scroll_to_caret();
    refresh_cursor_column();
    invalidate_area(nullptr);
}

void TextFieldView::move_right(bool extend) {
    if (extend && !selecting) {
        selection_anchor = cursor_position;
    }
    if (cursor_position < static_cast<std::int32_t>(wide_string_value().size())) {
        set_cursor_position(cursor_position + 1);
    }
    update_selecting_after_move(extend);
    scroll_to_caret();
    refresh_cursor_column();
    invalidate_area(nullptr);
}

void TextFieldView::move_up(bool extend) {
    if (extend && !selecting) {
        selection_anchor = cursor_position;
    }
    std::int32_t line = 0;
    std::int32_t column = 0;
    if (caret_line_column(&line, &column, true) && line - 1 >= 0) {
        auto remaining = line - 1;
        auto position = 0;
        for (std::int32_t index = 0; index < text_lines.count; ++index) {
            auto const size = static_cast<std::int32_t>(line_at(index).size());
            if (remaining == 0) {
                position += std::min(size - 1, cursor_column);
                break;
            }
            position += size;
            --remaining;
        }
        auto const length = static_cast<std::int32_t>(std::min(wide_string_value().size(), MAXIMUM_TEXT_LENGTH));
        set_cursor_position(position > 0 ? std::min(position, length) : 0);
    }
    update_selecting_after_move(extend);
    scroll_to_caret();
}

void TextFieldView::move_down(bool extend) {
    if (extend && !selecting) {
        selection_anchor = cursor_position;
    }
    std::int32_t line = 0;
    std::int32_t column = 0;
    if (caret_line_column(&line, &column, true)) {
        auto const lines = text_lines.count;
        auto position = 0;
        if (lines >= 1) {
            auto remaining = static_cast<std::int64_t>(static_cast<std::uint32_t>(line + 1));
            auto const target = static_cast<std::uint32_t>(line + 1);
            for (std::int32_t index = 0; index < lines; ++index) {
                auto const& text_line = line_at(index);
                auto const size = static_cast<std::int32_t>(text_line.size());
                if (remaining == 0) {
                    auto adjustment = -1;
                    if (static_cast<std::uint32_t>(lines - 1) <= target && size >= 1) {
                        adjustment = text_line[static_cast<std::size_t>(size - 1)] == NEWLINE_CHARACTER ? -1 : 0;
                    }
                    auto const reachable = size + adjustment;
                    position += std::min(reachable > 0 ? reachable : 0, cursor_column);
                    break;
                }
                position += size;
                --remaining;
            }
        }
        auto const length = static_cast<std::int32_t>(std::min(wide_string_value().size(), MAXIMUM_TEXT_LENGTH));
        set_cursor_position(position > 0 ? std::min(position, length) : 0);
    }
    update_selecting_after_move(extend);
    scroll_to_caret();
}

bool TextFieldView::copy_selection() {
    if (!selecting || selection_anchor == cursor_position) {
        return false;
    }
    auto const bounds = selection_bounds(selection_anchor, cursor_position);
    auto text = wide_string_value();
    auto const end = static_cast<std::size_t>(bounds.start + bounds.count);
    text.erase(end, text.size() - end);
    text.erase(0, static_cast<std::size_t>(bounds.start));
    System::set_clipboard_text(utf8_from_wide(text).c_str());
    return true;
}

bool TextFieldView::cut_selection() {
    if (!selecting || selection_anchor == cursor_position) {
        return false;
    }
    auto const bounds = selection_bounds(selection_anchor, cursor_position);
    auto text = wide_string_value();
    auto const end = static_cast<std::size_t>(bounds.start + bounds.count);
    text.erase(end, text.size() - end);
    text.erase(0, static_cast<std::size_t>(bounds.start));
    System::set_clipboard_text(utf8_from_wide(text).c_str());
    wide_string_value_for_writing().erase(static_cast<std::size_t>(bounds.start), static_cast<std::size_t>(bounds.count));
    if (cursor_position > selection_anchor) {
        set_cursor_position(selection_anchor);
    }
    selecting = false;
    refresh_text();
    return true;
}

bool TextFieldView::paste_clipboard() {
    std::string text;
    auto const result = System::clipboard_text(&text);
    if (!result) {
        return false;
    }
    if (value_type == TextFieldValueType::multiline) {
        std::string filtered;
        filtered.reserve(text.size());
        for (auto const character : text) {
            if (character != '\r') {
                filtered.push_back(character);
            }
        }
        text = std::move(filtered);
    } else if (auto const line_break = text.find_first_of("\n\r"); line_break != std::string::npos) {
        text.resize(line_break, '\0');
    }
    if (text.empty()) {
        return result;
    }
    std::wstring inserted;
    assign_wide_from_utf8(inserted, text.c_str());
    if (selecting && selection_anchor != cursor_position) {
        auto const bounds = selection_bounds(selection_anchor, cursor_position);
        wide_string_value_for_writing().erase(static_cast<std::size_t>(bounds.start), static_cast<std::size_t>(bounds.count));
        if (cursor_position > selection_anchor) {
            set_cursor_position(cursor_position - bounds.count);
        }
        selecting = false;
    }
    wide_string_value_for_writing().insert(static_cast<std::size_t>(cursor_position), inserted);
    if (wide_string_value().size() >= MAXIMUM_INSERTED_LENGTH) {
        engine::throw_runtime_exception("String too long");
    }
    set_cursor_position(cursor_position + static_cast<std::int32_t>(inserted.size()));
    refresh_text();
    return result;
}

void TextFieldView::cut() {
    cut_selection();
}

void TextFieldView::copy() {
    copy_selection();
}

void TextFieldView::paste() {
    paste_clipboard();
}

bool TextFieldView::key_down(KeyCode key, std::int32_t, KeyAction action) {
    auto const focused = has_focus();
    auto const function_key = key > KeyCode::page_down && key < KeyCode::keypad_0;
    if (function_key || !focused) {
        return false;
    }
    auto const consumed = has_focus() && !has_flag(TextFieldFlag::read_only) &&
                          (key < KeyCode::escape || key > KeyCode::return_key);
    auto const command = is_key_pressed(System::shortcut_modifier_key());
    auto const shift = is_key_pressed(KeyCode::shift);
    if (has_focus() && !has_flag(TextFieldFlag::read_only)) {
        blink_time = static_cast<std::int32_t>(System::milliseconds());
        caret_visible = true;
    }
    auto const multiline = value_type == TextFieldValueType::multiline;
    auto const finish_move = [&] {
        scroll_to_caret();
        invalidate_area(nullptr);
        refresh_cursor_column();
        return true;
    };
    auto const step_buddy_or = [&](bool up, auto&& fallback) {
        auto buddy = buddy_spin_button();
        if (buddy.get() == nullptr) {
            fallback();
            return true;
        }
        buddy->step_buddy(up);
        return true;
    };
    auto const page_lines = [&] {
        if (font == nullptr) {
            return 1;
        }
        Rect visible;
        if (!visible_rect(&visible)) {
            return 1;
        }
        auto const height = static_cast<float>(visible.height - vertical_padding * 2);
        auto const spacing = static_cast<float>(static_cast<std::int32_t>(std::ceil(font->line_spacing())));
        auto const pages = static_cast<std::int32_t>(std::ceil(height / spacing));
        return pages > 1 ? pages : 1;
    };
    switch (key) {
    case KeyCode::enter:
    case KeyCode::return_key:
        if (has_flag(TextFieldFlag::read_only)) {
            return consumed;
        }
        if (!multiline) {
            if (action == KeyAction::pressed) {
                commit_value();
                fire_commit_event();
            }
            return consumed;
        }
        if (action == KeyAction::pressed) {
            insert_character(NEWLINE_CHARACTER);
        }
        return true;
    case KeyCode::home: {
        if (action == KeyAction::released) {
            return true;
        }
        if (!shift) {
            selecting = false;
            set_cursor_position(multiline ? line_start() : 0);
            return finish_move();
        }
        if (!selecting) {
            selection_anchor = cursor_position;
        }
        set_cursor_position(multiline ? line_start() : 0);
        update_selecting_after_move(true);
        return finish_move();
    }
    case KeyCode::end: {
        if (action == KeyAction::released) {
            return true;
        }
        if (!shift) {
            selecting = false;
        } else if (!selecting) {
            selection_anchor = cursor_position;
        }
        auto const length = static_cast<std::int32_t>(std::min(wide_string_value().size(), MAXIMUM_TEXT_LENGTH));
        auto position = length;
        if (multiline) {
            position = cursor_position;
            for (auto index = cursor_position; index < length; ++index) {
                if (wide_string_value()[static_cast<std::size_t>(index)] == NEWLINE_CHARACTER) {
                    position = index;
                    break;
                }
                position = length;
            }
        }
        set_cursor_position(position);
        if (shift) {
            update_selecting_after_move(true);
        }
        return finish_move();
    }
    case KeyCode::c:
        if (!command || !this->can_copy()) {
            return consumed;
        }
        if (action == KeyAction::pressed) {
            copy_selection();
        }
        return true;
    case KeyCode::v:
        if (!command || !this->can_paste()) {
            return consumed;
        }
        if (action == KeyAction::pressed) {
            paste_clipboard();
        }
        return true;
    case KeyCode::x:
        if (!command || !this->can_cut()) {
            return consumed;
        }
        if (action == KeyAction::pressed) {
            cut_selection();
        }
        return true;
    case KeyCode::a:
        if (!command || !this->can_select_all()) {
            return consumed;
        }
        if (action == KeyAction::pressed) {
            select_whole_text();
        }
        return true;
    case KeyCode::down:
        if (action == KeyAction::released) {
            return true;
        }
        if (multiline) {
            move_down(shift);
            invalidate_area(nullptr);
            return true;
        }
        return step_buddy_or(false, [&] { move_right(shift); });
    case KeyCode::up:
        if (action == KeyAction::released) {
            return true;
        }
        if (multiline) {
            move_up(shift);
            invalidate_area(nullptr);
            return true;
        }
        return step_buddy_or(true, [&] { move_left(shift); });
    case KeyCode::left:
        if (action != KeyAction::released) {
            move_left(shift);
        }
        return true;
    case KeyCode::right:
        if (action != KeyAction::released) {
            move_right(shift);
        }
        return true;
    case KeyCode::page_up:
    case KeyCode::page_down:
        if (!multiline) {
            return consumed;
        }
        if (action == KeyAction::released) {
            return true;
        }
        for (auto remaining = page_lines(); remaining != 0; --remaining) {
            if (key == KeyCode::page_up) {
                move_up(shift);
            } else {
                move_down(shift);
            }
        }
        invalidate_area(nullptr);
        return true;
    case KeyCode::delete_key: {
        if (has_flag(TextFieldFlag::read_only)) {
            return consumed;
        }
        if (action == KeyAction::released) {
            return true;
        }
        if (selecting && selection_anchor != cursor_position) {
            auto const bounds = selection_bounds(selection_anchor, cursor_position);
            wide_string_value_for_writing().erase(static_cast<std::size_t>(bounds.start), static_cast<std::size_t>(bounds.count));
            if (cursor_position > selection_anchor) {
                set_cursor_position(cursor_position - bounds.count);
            }
            selecting = false;
            refresh_text();
            return true;
        }
        if (cursor_position < static_cast<std::int32_t>(wide_string_value().size())) {
            wide_string_value_for_writing().erase(static_cast<std::size_t>(cursor_position), 1);
            refresh_text();
        }
        return true;
    }
    default:
        return consumed;
    }
}

bool TextFieldView::character_typed(std::uint32_t character) {
    if (has_flag(TextFieldFlag::read_only)) {
        return false;
    }
    if (character == 8) {
        if (selecting && selection_anchor != cursor_position) {
            auto const bounds = selection_bounds(selection_anchor, cursor_position);
            wide_string_value_for_writing().erase(static_cast<std::size_t>(bounds.start), static_cast<std::size_t>(bounds.count));
            if (cursor_position > selection_anchor) {
                set_cursor_position(cursor_position - bounds.count);
            }
            selecting = false;
            refresh_text();
            return true;
        }
        selecting = false;
        if (wide_string_value().empty() || cursor_position - 1 < 0) {
            return true;
        }
        set_cursor_position(cursor_position - 1);
        wide_string_value_for_writing().erase(static_cast<std::size_t>(cursor_position), 1);
        refresh_text();
        return true;
    }
    if (character < 0x20 || (character & ~4) == 9) {
        return false;
    }
    if (value_type == TextFieldValueType::integer) {
        auto const is_digit = character - DIGIT_ZERO < DIGIT_COUNT;
        auto const signed_minus = character == MINUS_CHARACTER && minimum_integer < 0;
        auto const signed_plus = character == PLUS_CHARACTER && maximum_integer >= 0;
        if (!is_digit && !signed_minus && !signed_plus) {
            return false;
        }
    } else if (value_type == TextFieldValueType::number) {
        auto const accepted = character - DIGIT_ZERO < DIGIT_COUNT || character == PLUS_CHARACTER || character == MINUS_CHARACTER ||
                              (character & EXPONENT_CASE_MASK) == 0x45 || character == 0x2e ||
                              static_cast<std::int32_t>(static_cast<std::int8_t>(decimal_point)) == static_cast<std::int32_t>(character);
        if (!accepted) {
            return false;
        }
    }
    insert_character(static_cast<wchar_t>(character));
    return true;
}

bool TextFieldView::navigate(NavigationEvent const* event) {
    if (!has_focus() || !is_enabled()) {
        return false;
    }
    switch (event->command) {
    case NavigationCommand::up:
    case NavigationCommand::down: {
        if (event->pressed == NavigationPressState::released) {
            return false;
        }
        auto buddy = buddy_spin_button();
        if (buddy.get() == nullptr) {
            return false;
        }
        buddy->step_buddy(event->command == NavigationCommand::up);
        return true;
    }
    case NavigationCommand::stick_step: {
        if (event->pressed == NavigationPressState::released || !event->stick_active) {
            return false;
        }
        auto buddy = buddy_spin_button();
        if (buddy.get() == nullptr) {
            return false;
        }
        auto const angle = event->angle;
        auto const upwards = angle > -0.7853982f && angle < 0.7853982f;
        if (!upwards && !(angle < -2.3561945f) && !(angle > 2.3561945f)) {
            return false;
        }
        buddy->step_buddy(upwards);
        return true;
    }
    default:
        return false;
    }
}

std::int32_t TextFieldView::integer_value() const {
    auto* const self = const_cast<TextFieldView*>(this);
    std::int64_t parsed = 0;
    auto const matched = std::sscanf(self->string_value().c_str(), "%" SCNd64, &parsed) == 1;
    self->value = matched ? static_cast<double>(parsed) : 0.0;
    return static_cast<std::int32_t>(std::clamp(value, SATURATED_MINIMUM, SATURATED_MAXIMUM));
}

double TextFieldView::numeric_value() const {
    auto* const self = const_cast<TextFieldView*>(this);
    NumericLocaleScope const scope;
    double parsed = 0.0;
    self->value = std::sscanf(self->string_value().c_str(), "%lf", &parsed) == 1 ? parsed : 0.0;
    return value;
}

void TextFieldView::set_integer_value(std::int32_t new_value) {
    if (value_type == TextFieldValueType::integer) {
        new_value = std::min(std::max(minimum_integer, new_value), maximum_integer);
    }
    View::set_integer_value(new_value);
    set_string_value_checked(std::to_string(new_value).c_str());
}

void TextFieldView::set_numeric_value(double new_value) {
    if (value_type == TextFieldValueType::number) {
        if (new_value == 0.0 && std::signbit(new_value)) {
            new_value = 0.0;
        }
        auto const upper = new_value < maximum ? new_value : maximum;
        new_value = new_value > minimum ? upper : minimum;
    }
    View::set_numeric_value(new_value);
    if (value_type == TextFieldValueType::integer) {
        set_string_value_checked(std::to_string(static_cast<std::int32_t>(new_value)).c_str());
        return;
    }
    std::string formatted;
    {
        NumericLocaleScope const scope;
        engine::format_text(formatted, "%g", new_value);
    }
    set_string_value_checked(formatted.c_str());
}

namespace {
float rounding_bias(float value) {
    return value < 0.0f ? -0.49999988f : 0.5f;
}

std::int32_t clamped_column(std::int32_t column, std::int32_t length) {
    return column < 0 ? 0 : std::min(column, length);
}
}

std::uint32_t TextFieldView::style_color(std::int32_t position) const {
    auto const last = style_ranges.end();
    auto range = std::partition_point(style_ranges.begin(), last, [&](TextFieldStyleRange const& candidate) {
        return candidate.start + candidate.length <= position;
    });
    for (; range != last; ++range) {
        if (range->start > position) {
            break;
        }
        if (range->start + range->length > position) {
            return range->color;
        }
    }
    return foreground_color;
}

void TextFieldView::paint(Graphics* graphics) {
    auto const focused = has_focus();
    auto& item = *draw_item;
    item.rect = {.x = 0, .y = 0, .width = rect.width, .height = rect.height};
    item.enabled = is_enabled();
    item.hovered = (View::flags >> 1) & 1;
    item.focused = focused;
    auto const read_only = has_flag(TextFieldFlag::read_only);
    draw_item->draw_type = read_only ? DrawItemType::read_only_background : DrawItemType::background;
    item.paint(graphics);
    if (!has_flag(TextFieldFlag::borderless)) {
        draw_item->draw_type = read_only ? DrawItemType::read_only_border : DrawItemType::border;
        item.paint(graphics);
    }
    draw_skin(graphics, nullptr);
    if (font != nullptr) {
        paint_text(graphics, focused);
    }
    if (focused && !read_only) {
        paint_focus_border(graphics);
    }
    if (search_icon.source == nullptr) {
        return;
    }
    auto const current_scale = scale();
    auto const side = std::max(static_cast<std::int32_t>(current_scale * 16.0f + 0.5f), 1);
    auto* const icon = search_icon.icon(is_enabled(), {.width = side, .height = side});
    if (icon == nullptr) {
        return;
    }
    auto const inset = static_cast<std::int32_t>(current_scale * 3.0f + 0.5f);
    auto const previous_mode = graphics->set_blend_mode(BlendMode::alpha_blend);
    graphics->draw_bitmap(inset, inset, icon);
    graphics->set_blend_mode(previous_mode);
}

void TextFieldView::paint_text(Graphics* graphics, bool focused) {
    auto clipped = false;
    if (!has_flag(TextFieldFlag::borderless)) {
        auto const inner_width = rect.width - skin_inset * 2;
        auto const inner_height = rect.height - skin_inset * 2;
        if (inner_width >= 0 && inner_height >= 0) {
            Rect const inner = {.x = skin_inset, .y = skin_inset, .width = inner_width, .height = inner_height};
            graphics->push_clip(&inner, false);
            clipped = true;
        }
    }
    auto const saved_tab_width = graphics->tab_width;
    graphics->tab_width = 3;
    auto const text_x = scroll_offset + left_padding;
    auto const text_height = static_cast<std::int32_t>(font->height());
    auto const line_step = static_cast<std::int32_t>(std::ceil(font->line_spacing()));
    graphics->set_font(font.get());
    paint_selection(graphics, text_x, text_height, line_step);
    graphics->line_start_x = text_x;
    if (style_ranges.begin() == style_ranges.end()) {
        paint_lines(graphics, text_x, line_step);
    } else {
        paint_styled_lines(graphics, text_x, line_step);
    }
    if (focused && !has_flag(TextFieldFlag::read_only) && caret_visible) {
        paint_caret(graphics, text_height);
    }
    graphics->tab_width = saved_tab_width;
    if (clipped) {
        graphics->pop_clip();
    }
}

void TextFieldView::paint_selection(Graphics* graphics, std::int32_t text_x, std::int32_t text_height, std::int32_t line_step) {
    if (!selecting || selection_anchor == cursor_position) {
        return;
    }
    auto const high = std::max(selection_anchor, cursor_position);
    auto const low = std::min(selection_anchor, cursor_position);
    if (high - low <= 0) {
        return;
    }
    auto const active = window != nullptr && window->active && has_focus();
    auto const color = active ? selection_color : inactive_selection_color;
    if (value_type == TextFieldValueType::multiline) {
        graphics->set_color(color);
        auto line_start = 0;
        auto top = vertical_padding;
        for (std::int32_t index = 0; index < text_lines.count; ++index) {
            auto const& line = line_at(index);
            auto const length = static_cast<std::int32_t>(line.size());
            auto const start = clamped_column(low - line_start, length);
            auto const end = clamped_column(high - line_start, length);
            if (end > start) {
                auto const before = start >= 1 ? text_width(line.data(), 0, static_cast<std::size_t>(start)) : 0.0f;
                auto const selected = text_width(line.data(), static_cast<std::size_t>(start), static_cast<std::size_t>(end));
                Rect const area = {.x = static_cast<std::int32_t>(std::floor(before + static_cast<float>(text_x))),
                                   .y = top,
                                   .width = static_cast<std::int32_t>(std::ceil(selected)),
                                   .height = line_step};
                graphics->fill_rect(&area);
            }
            line_start += length;
            top += line_step;
        }
        return;
    }
    if (text_lines.count < 1 || low < 0) {
        return;
    }
    auto const& line = line_at(0);
    auto const size = static_cast<std::int64_t>(line.size());
    if (low > size || high > size) {
        return;
    }
    auto const before = text_width(line.data(), 0, static_cast<std::size_t>(low));
    auto const selected = text_width(line.data(), static_cast<std::size_t>(low), static_cast<std::size_t>(high));
    graphics->set_color(color);
    auto const offset = static_cast<std::int32_t>(before + rounding_bias(before));
    Rect const area = {
        .x = text_x + offset - 1, .y = vertical_padding, .width = static_cast<std::int32_t>(std::ceil(selected)), .height = text_height};
    graphics->fill_rect(&area);
}

void TextFieldView::paint_lines(Graphics* graphics, std::int32_t text_x, std::int32_t line_step) {
    graphics->set_color(foreground_color);
    auto top = vertical_padding;
    for (std::int32_t index = 0; index < text_lines.count; ++index) {
        auto const& line = line_at(index);
        graphics->draw_wide_text(text_x, top, LabelAlignment::start, LabelAlignment::start, line.data(), line.size());
        top += line_step;
    }
}

void TextFieldView::paint_styled_lines(Graphics* graphics, std::int32_t text_x, std::int32_t line_step) {
    std::wstring segment;
    auto const default_color = foreground_color;
    graphics->set_color(default_color);
    auto current_color = default_color;
    auto top = vertical_padding;
    std::int32_t offset = 0;
    for (std::int32_t index = 0; index < text_lines.count; ++index) {
        auto const& line = line_at(index);
        std::int32_t pen_x = text_x;
        segment.clear();
        for (std::size_t column = 0; column < line.size(); ++column) {
            auto const color = style_color(offset);
            if (offset == 0) {
                graphics->set_color(color);
                current_color = color;
            } else if (color != current_color) {
                graphics->draw_wide_text(pen_x, top, LabelAlignment::start, LabelAlignment::start, segment.data(), segment.size());
                std::int32_t unused_y = 0;
                graphics->text_position(&pen_x, &unused_y);
                graphics->set_color(color);
                segment.clear();
                current_color = color;
            }
            segment.push_back(line[column]);
            ++offset;
        }
        if (!segment.empty()) {
            graphics->draw_wide_text(pen_x, top, LabelAlignment::start, LabelAlignment::start, segment.data(), segment.size());
        }
        top += line_step;
    }
}

void TextFieldView::paint_caret(Graphics* graphics, std::int32_t text_height) {
    graphics->set_color(foreground_color);
    auto const position = caret_point();
    auto const x = static_cast<float>(position.x);
    graphics->draw_antialiased_line(x, static_cast<float>(position.y), x, static_cast<float>(position.y + text_height));
}

void TextFieldView::paint_focus_border(Graphics* graphics) {
    auto& border = *focus_border;
    auto const& insets = focus_border->view_insets;
    border.rect = {.x = -insets.left,
                   .y = -insets.top,
                   .width = insets.left + rect.width + insets.right,
                   .height = insets.top + rect.height + insets.bottom};
    if (!graphics->has_pushed_clip()) {
        graphics->push_clip(&border.rect, false);
        border.paint(graphics);
        graphics->pop_clip();
        return;
    }
    Rect saved_clip;
    graphics->clip_rect(&saved_clip);
    graphics->pop_clip();
    graphics->push_clip(&border.rect, false);
    border.paint(graphics);
    graphics->pop_clip();
    graphics->push_clip(&saved_clip, false);
}

Point TextFieldView::caret_point() {
    if (font == nullptr) {
        return Point{};
    }
    auto const left = left_padding;
    auto const scroll = scroll_offset;
    auto top = vertical_padding;
    auto const spacing = font->line_spacing();
    auto const x = left + scroll - 1;
    auto const caret_offset = [&](wchar_t const* text, std::size_t length) {
        auto const width = font->text_width(text, length);
        return static_cast<std::int32_t>(width + rounding_bias(width));
    };
    if (value_type != TextFieldValueType::multiline) {
        if (text_lines.count < 1) {
            return Point{.x = x, .y = top};
        }
        auto const& line = line_at(0);
        auto const size = static_cast<std::int32_t>(line.size());
        auto const column = cursor_position > 0 ? std::min(cursor_position, size) : 0;
        return Point{.x = x + caret_offset(line.data(), static_cast<std::size_t>(column)), .y = top};
    }
    auto const count = text_lines.count;
    if (count < 1) {
        return Point{.x = x, .y = top};
    }
    auto const step = static_cast<std::int32_t>(std::ceil(spacing));
    auto const bottom = count * step + top;
    auto start = 0;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const& line = line_at(index);
        auto const size = static_cast<std::int32_t>(line.size());
        auto const end = start + size;
        auto const relative = cursor_position - start;
        auto const holds_caret = relative >= 0 && cursor_position <= end &&
                                 (size < 1 || cursor_position != end || line[static_cast<std::size_t>(size - 1)] != NEWLINE_CHARACTER);
        if (holds_caret) {
            return Point{.x = x + caret_offset(line.data(), static_cast<std::size_t>(relative)), .y = top};
        }
        top += step;
        start = end;
    }
    return Point{.x = x, .y = bottom};
}

std::int32_t TextFieldView::character_index_at(Point const* point) {
    std::int32_t result = 0;
    if (font != nullptr) {
        auto const target = static_cast<float>(point->x - (left_padding + scroll_offset));
        auto const best_prefix = [&](std::wstring const& line) {
            std::int32_t best = 0;
            auto previous = 0.0f;
            for (std::size_t length = 1; length <= line.size(); ++length) {
                auto const width = text_width(line.data(), 0, length);
                auto const middle = previous + (width - previous) * 0.5f;
                if (middle < target) {
                    best = static_cast<std::int32_t>(length);
                }
                previous = width;
            }
            return best;
        };
        if (value_type != TextFieldValueType::multiline) {
            if (text_lines.count >= 1) {
                result = best_prefix(line_at(0));
            }
        } else if (auto const lines = text_lines.count; lines != 0) {
            auto const step = static_cast<std::int32_t>(std::ceil(font->line_spacing()));
            auto const row = step < 1 ? 0 : (point->y - vertical_padding) / step;
            auto const last = lines - 1;
            auto const& last_line = line_at(last);
            auto rows = lines;
            auto prefix = 0;
            if (row < lines || last_line.empty() || last_line.back() != NEWLINE_CHARACTER) {
                rows = row > 0 ? std::min(row, last) : 0;
                auto const& line = line_at(rows);
                prefix = best_prefix(line);
                if (!line.empty() && prefix == static_cast<std::int32_t>(line.size()) && line.back() == NEWLINE_CHARACTER) {
                    prefix -= 1;
                }
            }
            auto sum = 0;
            for (std::int32_t index = 0; index < rows; ++index) {
                sum += static_cast<std::int32_t>(line_at(index).size());
            }
            result = sum + prefix;
        }
    }
    auto const length = static_cast<std::int32_t>(std::min(wide_string_value().size(), MAXIMUM_TEXT_LENGTH));
    return result > 0 ? std::min(result, length) : 0;
}

std::wstring const& TextFieldView::text_line_at(std::int64_t index) const {
    ASSERT(index < text_lines.count);
    return text_lines.lines[index];
}

std::wstring const& TextFieldView::line_at(std::int64_t index) const {
    return text_line_at(index);
}

std::int32_t TextFieldView::widest_line_width() {
    if (font == nullptr || text_lines.count < 1) {
        return 0;
    }
    auto widest = std::int32_t{0};
    for (std::int64_t index = 0; index != text_lines.count; ++index) {
        auto const& line = text_line_at(index);
        auto const width = static_cast<std::int32_t>(std::ceil(font->text_width(line.data(), line.size())));
        widest = widest > width ? widest : width;
    }
    return widest;
}

IntrusivePointer<SpinButtonView> TextFieldView::buddy_spin_button() {
    IntrusivePointer<SpinButtonView> buddy;
    if (identifier.empty()) {
        return buddy;
    }
    auto* const owner = window;
    if (owner == nullptr) {
        return buddy;
    }
    FindBuddySpinButtonViewIterator searcher(this);
    owner->content_view_object()->iterate(&searcher);
    if (searcher.found_spin_button != nullptr) {
        buddy = IntrusivePointer<SpinButtonView>::retained(searcher.found_spin_button.get());
    }
    return buddy;
}

void TextFieldView::set_font_object(Font* new_font) {
    if (font.get() == new_font) {
        return;
    }
    font = IntrusivePointer<Font>::retained(new_font);
    tab_width_cached = false;
    tab_width = 0.0f;
    invalidate_area(nullptr);
}

void TextFieldView::set_cursor_position(std::int32_t position) {
    if (cursor_position == position) {
        return;
    }
    cursor_position = position;
    fire_event(ViewEvent::cursor_position_changed, 0, Variant{}, Variant{});
}

void TextFieldView::clear_style_ranges() {
    if (style_ranges.empty()) {
        return;
    }
    style_ranges.clear();
    invalidate_area(nullptr);
}

void TextFieldView::add_style_range(std::int32_t start, std::int32_t length, std::uint32_t color) {
    style_ranges.emplace_back(TextFieldStyleRange{.start = start, .length = length, .color = color});
    std::sort(style_ranges.begin(), style_ranges.end(), [](TextFieldStyleRange const& left, TextFieldStyleRange const& right) {
        return left.start < right.start;
    });
    invalidate_area(nullptr);
}

void TextFieldView::set_integer_range(std::int32_t new_minimum, std::int32_t new_maximum) {
    minimum_integer = new_minimum;
    maximum_integer = new_maximum;
    if (value_type != TextFieldValueType::integer) {
        return;
    }
    this->set_integer_value(integer_value());
}

void TextFieldView::set_number_range(double new_minimum, double new_maximum) {
    minimum = new_minimum;
    maximum = new_maximum;
    if (value_type != TextFieldValueType::number) {
        return;
    }
    this->set_numeric_value(this->numeric_value());
}

bool TextFieldView::can_copy() const {
    return selecting && selection_anchor != cursor_position;
}

void TextFieldView::set_read_only(bool read_only) {
    auto const current = flags;
    if (has_flag(TextFieldFlag::read_only) == read_only) {
        return;
    }
    flags = (current & ~static_cast<std::uint32_t>(TextFieldFlag::read_only)) | (read_only ? static_cast<std::uint32_t>(TextFieldFlag::read_only) : 0u);
    invalidate_area(nullptr);
}

void TextFieldView::set_value_type(TextFieldValueType new_value_type) {
    if (value_type == new_value_type) {
        return;
    }
    value_type = new_value_type;
    switch (new_value_type) {
    case TextFieldValueType::multiline:
        refresh_text();
        break;
    case TextFieldValueType::integer:
        this->set_integer_value(integer_value());
        break;
    case TextFieldValueType::number:
        this->set_numeric_value(this->numeric_value());
        break;
    default:
        break;
    }
    invalidate_area(nullptr);
}

float TextFieldView::text_width(wchar_t const* text, std::size_t first, std::size_t last) {
    if (font == nullptr) {
        return 0.0f;
    }
    auto width = 0.0f;
    auto segment = first;
    for (auto position = first; position < last; ++position) {
        if (text[position] != L'\t') {
            continue;
        }
        if (position > segment) {
            width += font->text_width(text + segment, position - segment);
        }
        if (font != nullptr && !tab_width_cached) {
            tab_width_cached = true;
            std::array<wchar_t, 3> const spaces = {L' ', L' ', L' '};
            tab_width = font->text_width(spaces.data(), spaces.size());
        }
        width += tab_width;
        segment = position + 1;
    }
    if (segment < last) {
        width += font->text_width(text + segment, last - segment);
    }
    return width;
}

IntrusivePointer<View> TextFieldView::clone() {
    auto created = create_text_field_view(flags, value_type);
    auto* field = created.release_ownership();
    IntrusivePointer<View> result{field};
    copy_properties(field);
    return result;
}

namespace {
constexpr std::uint32_t text_field_draw_only_flag = 0x4;

constexpr std::int32_t TEXT_FIELD_PADDING = 3;

constexpr std::int32_t TEXT_FIELD_BOTTOM_PADDING = 2;
}

TextFieldView::~TextFieldView() {
    draw_item->text_field = nullptr;
}

void TextFieldView::set_enabled(bool enabled) {
    if (is_enabled() == enabled) {
        return;
    }
    View::set_enabled(enabled);
    if (is_enabled()) {
        set_background_color(enabled_background_color);
        set_foreground_color(text_color);
        return;
    }
    set_background_color(disabled_background_color);
    set_foreground_color(disabled_text_color);
}

TextFieldView::TextFieldView(std::uint32_t new_flags, TextFieldValueType new_value_type) : flags(new_flags), value_type(new_value_type) {
    decimal_point = locale_decimal_point();
    auto* item = new DrawItem();
    item->text_field = this;
    item->apply_current_skin();
    draw_item.reset(item);
    auto* border = new FocusBorder();
    border->apply_current_skin();
    focus_border.reset(border);
    View::flags |= static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
    auto const right = value_type == TextFieldValueType::multiline ? 1 : TEXT_FIELD_PADDING;
    left_padding = TEXT_FIELD_PADDING;
    right_padding = right;
    vertical_padding = TEXT_FIELD_BOTTOM_PADDING;
    if ((flags & text_field_draw_only_flag) == 0) {
        auto const inset = skin_inset;
        left_padding = inset + TEXT_FIELD_PADDING;
        right_padding = inset + right;
        vertical_padding = inset + TEXT_FIELD_BOTTOM_PADDING;
    }
    set_animated(true);
}

char const* TextFieldView::skin_class_name() const {
    return "textFieldView";
}

TextFieldView* TextFieldView::as_text_field_view() {
    return this;
}
}
