#include "nolimits/key_setting_table_view.hpp"

#include "engine/allege.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/selection_gui_rect_element_object.hpp"
#include "engine/scalar_math.hpp"
#include "engine/wide_text.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/setup_dialog.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

namespace {

using engine::gui::Font;
using engine::gui::Graphics;
using engine::gui::Point;
using engine::gui::Rect;
using engine::gui::Variant;

constexpr std::uint32_t LIGHT_TEXT = 0xff000000;
bool is_selection_key(engine::KeyCode key) {
    return key == engine::KeyCode::enter || key == engine::KeyCode::return_key || key == engine::KeyCode::space;
}

}

struct EntryHit {
    std::int32_t index = -1;
    bool in_cell = false;
};

EntryHit KeySettingTableView::hit_test(Point const* point) const {
    EntryHit hit;
    auto const x = point->x;
    auto const y = point->y;
    if (y < 0) {
        return hit;
    }
    auto const count = static_cast<std::int32_t>(entries.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto const& entry = entries[static_cast<std::size_t>(index)];
        if (y < entry.row.y) {
            continue;
        }
        if (y >= entry.row.height + entry.row.y + spacing) {
            continue;
        }
        hit.index = index;
        if (x >= entry.cell.x && x < entry.cell.width + entry.cell.x && y >= entry.cell.y) {
            hit.in_cell = y < entry.cell.height + entry.cell.y;
        }
        return hit;
    }
    return hit;
}

bool KeySettingTableView::select_hit(EntryHit hit) {
    auto index = hit.index;
    if (index != selected_entry) {
        auto select = true;
        if (index != -1 && !entries[static_cast<std::size_t>(index)].assignable) {
            index = selected_entry;
            select = false;
        }
        if (select) {
            selected_entry = index;
            invalidate_area(nullptr);
            index = selected_entry;
        }
    }
    if (index == -1) {
        return false;
    }
    if (!has_focus()) {
        set_focused(true);
    }
    return true;
}

bool KeySettingTableView::fire_empty_event(engine::gui::ViewEvent type, std::int32_t argument) {
    Variant first;
    Variant second;
    return fire_checked_event(type, argument, &first, &second);
}

void KeySettingTableView::select_found_entry(std::int64_t found) {
    selected_entry = static_cast<std::int32_t>(found);
    if (static_cast<std::int32_t>(found) >= 0 && entries.size() > static_cast<std::uint64_t>(found)) {
        scroll_rect_visible(&entries[static_cast<std::size_t>(found)].row);
    }
    waiting_for_input = false;
    invalidate_area(nullptr);
}

KeySettingTableView::KeySettingTableView() {
    highlight.reset(new engine::gui::SelectionGUIRectElementObject());
    flags |= static_cast<std::uint32_t>(engine::gui::ViewFlag::focusable);
    apply_current_skin();
}

KeySettingTableView::~KeySettingTableView() = default;

void KeySettingTableView::apply_skin(engine::gui::Skin* skin) {
    engine::gui::View::apply_skin(skin);
    large_font = engine::gui::skin_font(skin, "larger", false, 0);
    title_font = engine::gui::skin_font(skin, "title", false, 0);
    layout();
}

void KeySettingTableView::layout() {
    if (laying_out) {
        return;
    }
    laying_out = true;
    std::int32_t width = 0;
    std::int32_t height = 0;
    if (!entries.empty() && title_font != nullptr && large_font != nullptr) {
        large_line_height = static_cast<std::int32_t>(std::ceil(large_font->height()));
        auto const scaled = engine::gui::scale() * 8.0f;
        padding = static_cast<std::int32_t>(scaled + (!(scaled >= 0.0f) ? -0.49999988f : 0.5f));
        spacing = static_cast<std::int32_t>(std::ceil(engine::gui::scale()));
        auto const title_line_height = static_cast<std::int32_t>(std::ceil(title_font->height()));
        auto const double_spacing = spacing * 2;
        auto const large_extent = large_line_height + padding * 2;
        auto const title_extent = double_spacing + title_line_height;
        auto const row_height = large_extent > title_extent ? large_extent : title_extent;
        auto const cell_height = row_height - double_spacing;
        std::wstring wide;
        std::int32_t maximum_cell_width = 0;
        for (auto& entry : entries) {
            engine::assign_wide_from_utf8(wide, entry.input_text.c_str());
            auto const measured = static_cast<std::int32_t>(std::ceil(title_font->text_width(wide.data(), wide.size()))) + padding * 2;
            entry.cell.width = measured;
            maximum_cell_width = measured > maximum_cell_width ? measured : maximum_cell_width;
        }
        auto& first = entries[0];
        engine::assign_wide_from_utf8(wide, first.name.c_str());
        first.cell.x = static_cast<std::int32_t>(std::ceil(large_font->text_width(wide.data(), wide.size()))) + padding * 2;
        first.cell.y = spacing;
        first.cell.width = maximum_cell_width;
        first.cell.height = cell_height;
        first.row.x = 0;
        auto const first_width = maximum_cell_width + first.cell.x + spacing;
        first.row.width = first_width;
        first.row.height = row_height;
        first.row.y = 0;
        width = first_width > 0 ? first_width : 0;
        height = row_height;
        for (std::size_t index = 1; index < entries.size(); ++index) {
            auto& entry = entries[index];
            engine::assign_wide_from_utf8(wide, entry.name.c_str());
            entry.cell.x = static_cast<std::int32_t>(std::ceil(large_font->text_width(wide.data(), wide.size()))) + padding * 2;
            auto const top = spacing + height;
            entry.cell.y = spacing + top;
            entry.cell.width = maximum_cell_width;
            entry.cell.height = cell_height;
            entry.row.x = 0;
            auto const entry_width = maximum_cell_width + entry.cell.x + spacing;
            entry.row.width = entry_width;
            entry.row.height = row_height;
            entry.row.y = top;
            height = top + row_height;
            width = width > entry_width ? width : entry_width;
        }
        for (auto& entry : entries) {
            auto const view_width = rect.width;
            entry.cell.x = view_width - (entry.cell.width + spacing);
            entry.row.width = view_width;
        }
    } else {
        large_line_height = 0;
        padding = 0;
    }
    set_preferred_size(width, height);
    if (selected_entry != -1 && !(entries.size() > static_cast<std::uint64_t>(static_cast<std::int64_t>(selected_entry)))) {
        selected_entry = -1;
    }
    laying_out = false;
}

void KeySettingTableView::paint(Graphics* graphics) {
    auto const light_skin = !engine::gui::is_dark_skin();
    auto const selected_text_color = light_skin ? UINT32_MAX : LIGHT_TEXT;
    auto const dimmed_text_color = light_skin ? 0xff808080 : 0xff707070;
    auto const enabled_text_color = light_skin ? LIGHT_TEXT : 0xffc8c8c8;
    graphics->set_color(light_skin ? UINT32_MAX : 0xff252222);
    Rect const background = {.x = 0, .y = 0, .width = rect.width, .height = rect.height};
    graphics->fill_rect(&background);
    if (large_font == nullptr || title_font == nullptr || entries.empty()) {
        return;
    }
    auto const count = entries.size();
    auto const highlight_row = [&](KeySettingEntry const& entry) {
        highlight->rect = entry.row;
        auto focused = has_focus();
        if (focused) {
            focused = window->active != 0 && engine::gui::is_application_active();
        }
        static_cast<engine::gui::SelectionGUIRectElementObject*>(highlight.get())->selection_focused = focused ? 1 : 0;
        highlight->paint(graphics);
    };
    auto const draw_cell_text = [&](KeySettingEntry const& entry, bool highlighted) {
        std::uint32_t color = 0xff000000;
        char const* text = entry.input_text.c_str();
        if (!entry.assignable) {
            color = 0xff808080;
        } else if (highlighted && waiting_for_input) {
            color = 0xffffffff;
            text = "Press Any Key";
        }
        graphics->set_color(color);
        graphics->set_font(title_font.get());
        graphics->print_c_text(entry.cell.x + engine::half_toward_zero(entry.cell.width), entry.cell.y + engine::half_toward_zero(entry.cell.height),
                               engine::gui::LabelAlignment::fill, engine::gui::LabelAlignment::fill, text);
    };
    auto const draw_name = [&](KeySettingEntry const& entry, bool highlighted) {
        std::uint32_t color = dimmed_text_color;
        if (entry.assignable) {
            color = highlighted ? selected_text_color : enabled_text_color;
        }
        graphics->set_color(color);
        graphics->set_font(large_font.get());
        graphics->print_text(padding + entry.row.x, entry.row.y + engine::half_toward_zero(entry.row.height), engine::gui::LabelAlignment::start,
                             engine::gui::LabelAlignment::fill, entry.name);
        if (entry.assignable) {
            graphics->set_color(0xffd3d3d3);
            graphics->fill_rect(&entry.cell);
        }
    };
    auto const& first = entries[0];
    auto first_highlighted = false;
    if (selected_entry == 0 && window != nullptr) {
        highlight_row(first);
        first_highlighted = true;
    }
    draw_name(first, first_highlighted);
    draw_cell_text(first, first_highlighted);
    auto separator_y = first.row.height + first.row.y;
    for (std::size_t index = 1; index < count; ++index) {
        auto const& entry = entries[index];
        graphics->set_color(0xffd3d3d3);
        graphics->draw_line(0, separator_y, rect.width, separator_y);
        auto highlighted = false;
        if (static_cast<std::int32_t>(index) == selected_entry && window != nullptr) {
            highlight_row(entry);
            highlighted = true;
        }
        draw_name(entry, highlighted);
        draw_cell_text(entry, highlighted);
        separator_y = entry.row.height + entry.row.y;
    }
}

void KeySettingTableView::size_changed(engine::gui::Size const* size) {
    engine::gui::View::size_changed(size);
    layout();
}

void KeySettingTableView::add_entry(KeySettingEntry const* entry) {
    ASSERT(entries.size() < std::size_t(INT32_MAX - 1));
    entries.emplace_back(*entry);
    layout();
}

void KeySettingTableView::entry_changed() {
    if (selected_entry == -1) {
        return;
    }
    waiting_for_input = false;
    invalidate_area(nullptr);
    Variant first;
    Variant second;
    fire_event(engine::gui::ViewEvent::key_setting_changed, selected_entry, first, second);
}

bool KeySettingTableView::mouse_button(engine::MouseButton button, bool down, Point const* point, engine::KeyModifier const*) {
    if (!is_enabled()) {
        return false;
    }
    auto const hit = hit_test(point);
    if (!select_hit(hit)) {
        return false;
    }
    if (!down || !waiting_for_input || !hit.in_cell) {
        return false;
    }
    if (fire_empty_event(engine::gui::ViewEvent::key_setting_button, static_cast<std::int32_t>(button))) {
        auto& selected = entries[static_cast<std::size_t>(selected_entry)];
        if (selected.button != button) {
            selected.button = button;
            entry_changed();
        }
        waiting_for_input = false;
        invalidate_area(nullptr);
    }
    return true;
}

bool KeySettingTableView::mouse_double_click(engine::MouseButton button, Point const* point) {
    auto const enabled = is_enabled();
    if (!enabled) {
        return false;
    }
    auto const hit = hit_test(point);
    if (!select_hit(hit)) {
        return enabled;
    }
    if (!waiting_for_input) {
        if (button == MouseButton::left) {
            waiting_for_input = true;
            invalidate_area(nullptr);
        }
        return enabled;
    }
    if (!hit.in_cell) {
        return enabled;
    }
    if (fire_empty_event(engine::gui::ViewEvent::key_setting_button, static_cast<std::int32_t>(button))) {
        auto& selected = entries[static_cast<std::size_t>(selected_entry)];
        if (selected.button != button) {
            selected.button = button;
            entry_changed();
        }
    }
    return enabled;
}

bool KeySettingTableView::key_down(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action) {
    if (!has_focus()) {
        return false;
    }
    auto const selected = selected_entry;
    if (!waiting_for_input || selected == -1) {
        if (is_selection_key(key)) {
            if (selected == -1) {
                return false;
            }
            if (action == engine::KeyAction::released) {
                waiting_for_input = true;
                invalidate_area(nullptr);
            }
            return true;
        }
        if (key == engine::KeyCode::down) {
            if (entries.empty()) {
                return false;
            }
            if (action == engine::KeyAction::released) {
                return true;
            }
            auto const count = static_cast<std::int64_t>(static_cast<std::int32_t>(entries.size()));
            for (std::int64_t candidate = static_cast<std::int64_t>(selected) + 1; candidate < count; ++candidate) {
                if (entries[static_cast<std::size_t>(candidate)].assignable) {
                    if (selected != static_cast<std::int32_t>(candidate)) {
                        select_found_entry(candidate);
                    }
                    return true;
                }
            }
            return true;
        }
        if (key != engine::KeyCode::up) {
            return false;
        }
        if (entries.empty()) {
            return false;
        }
        if (action == engine::KeyAction::released) {
            return true;
        }
        auto const count = static_cast<std::int32_t>(entries.size());
        auto start = selected == -1 ? count : selected;
        while (start >= 1) {
            --start;
            if (entries[static_cast<std::size_t>(start)].assignable) {
                if (selected != start) {
                    select_found_entry(start);
                }
                return true;
            }
        }
        return true;
    }
    if (action == engine::KeyAction::released) {
        waiting_for_input = false;
        invalidate_area(nullptr);
        return true;
    }
    if (action != engine::KeyAction::pressed) {
        return true;
    }
    auto& entry = entries[selected];
    auto const clear_button = [&]() {
        auto const index = selected_entry;
        if (index == -1) {
            return;
        }
        auto& current = entries[static_cast<std::size_t>(index)];
        if (current.button == MouseButton::none) {
            return;
        }
        current.button = MouseButton::none;
        entry_changed();
    };
    auto const key_code = static_cast<std::uint8_t>(key);
    if (keyboard_mode) {
        if (scan_code == 0) {
            return true;
        }
        if (!fire_empty_event(engine::gui::ViewEvent::key_setting_key, scan_code)) {
            return true;
        }
        if (clear_code == key_code) {
            if (entry.button != MouseButton::none) {
                clear_button();
            } else if (entry.second_key == 0) {
                set_key(0);
            } else {
                set_second_key(0);
            }
            return true;
        }
        if (entry.key == scan_code || entry.second_key == scan_code) {
            return true;
        }
        if (!entry.second_input_enabled || entry.key == 0) {
            set_key(static_cast<std::uint8_t>(scan_code));
            return true;
        }
        if (entry.second_key == 0) {
            set_second_key(static_cast<std::uint8_t>(scan_code));
            return true;
        }
        if (entry.key != entry.second_key) {
            entry.key = entry.second_key;
        }
        entry.second_key = static_cast<std::uint8_t>(scan_code);
        entry_changed();
        return true;
    }
    if (key == engine::KeyCode::none) {
        return true;
    }
    if (!fire_empty_event(engine::gui::ViewEvent::key_setting_alternative_code, key_code)) {
        return true;
    }
    if (clear_code == key_code) {
        if (entry.button != MouseButton::none) {
            clear_button();
        } else if (entry.second_alternative_code == 0) {
            set_alternative_code(0);
        } else {
            set_second_alternative_code(0);
        }
        return true;
    }
    if (entry.alternative_code == key_code || entry.second_alternative_code == key_code) {
        return true;
    }
    if (!entry.second_input_enabled || entry.alternative_code == 0) {
        set_alternative_code(key_code);
        return true;
    }
    if (entry.second_alternative_code == 0) {
        set_second_alternative_code(key_code);
        return true;
    }
    if (entry.alternative_code != entry.second_alternative_code) {
        entry.alternative_code = entry.second_alternative_code;
    }
    entry.second_alternative_code = key_code;
    entry_changed();
    return true;
}

void KeySettingTableView::focus_lost(engine::gui::FocusReason) {
    if (selected_entry != -1) {
        invalidate_area(nullptr);
    }
}

void KeySettingTableView::focus_gained(engine::gui::FocusReason) {
    if (selected_entry != -1) {
        return;
    }
    if (entries.empty()) {
        return;
    }
    auto const count = static_cast<std::int32_t>(entries.size());
    for (std::int32_t index = 0; index < count; ++index) {
        if (!entries[static_cast<std::size_t>(index)].assignable) {
            continue;
        }
        selected_entry = index;
        if (index >= 0 && entries.size() > static_cast<std::uint64_t>(index)) {
            scroll_rect_visible(&entries[static_cast<std::size_t>(index)].row);
        }
        invalidate_area(nullptr);
        return;
    }
}

bool KeySettingTableView::character_typed(std::uint32_t) {
    if (!waiting_for_input) {
        return false;
    }
    return has_focus();
}

KeySettingEntry const* KeySettingTableView::entry(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, entries.size());
    return &entries[position];
}

bool KeySettingTableView::accepts_focus() {
    if (!is_enabled()) {
        return false;
    }
    return !entries.empty();
}

void KeySettingTableView::set_key(std::uint8_t code) {
    if (!keyboard_mode || selected_entry == -1) {
        return;
    }
    auto& selected = entries[selected_entry];
    if (selected.key == code) {
        return;
    }
    selected.key = code;
    entry_changed();
}

void KeySettingTableView::set_second_key(std::uint8_t code) {
    if (!keyboard_mode || selected_entry == -1) {
        return;
    }
    auto& selected = entries[selected_entry];
    if (selected.second_key == code || !selected.second_input_enabled) {
        return;
    }
    selected.second_key = code;
    entry_changed();
}

void KeySettingTableView::set_alternative_code(std::uint8_t code) {
    if (keyboard_mode || selected_entry == -1) {
        return;
    }
    auto& selected = entries[selected_entry];
    if (selected.alternative_code == code) {
        return;
    }
    selected.alternative_code = code;
    entry_changed();
}

void KeySettingTableView::set_second_alternative_code(std::uint8_t code) {
    if (keyboard_mode || selected_entry == -1) {
        return;
    }
    auto& selected = entries[selected_entry];
    if (selected.second_alternative_code == code || !selected.second_input_enabled) {
        return;
    }
    selected.second_alternative_code = code;
    entry_changed();
}

void KeySettingTableView::propagate_command(std::int32_t edited_index, std::size_t command_index, SettingsCommand const& command,
                                             MouseButton button) {
    auto const count = entries.size();
    for (std::size_t index = 0; index < count; ++index) {
        if (static_cast<std::uint64_t>(static_cast<std::int64_t>(edited_index)) == index) {
            continue;
        }
        auto& entry = entries[index];
        if (static_cast<std::uint64_t>(entry.command_index) != command_index) {
            continue;
        }
        entry.key = command.key;
        entry.second_key = command.second_key;
        entry.button = button;
        command.input_text(entry.input_text, false);
        return;
    }
}
}
