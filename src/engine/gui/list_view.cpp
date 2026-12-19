#include "engine/gui/list_view.hpp"

#include "engine/bitmap.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_pointer_state.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_proxy.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/selection_gui_rect_element_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material_shader.hpp"
#include "engine/ref_object.hpp"
#include "engine/renderer.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/unicode_character.hpp"
#include "engine/wide_text.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

namespace engine::gui {
void ListView::mark_selected_items(std::int32_t selected_index) {
    std::int32_t index = 0;
    for (auto const& item : items) {
        item->selected = index == selected_index;
        ++index;
    }
}

std::size_t ListView::line_end_index(std::wstring const& text) {
    std::size_t index = 0;
    while (true) {
        auto const character = static_cast<std::uint32_t>(text.data()[index]);
        if (character == 0 || character == '\n' || character == '\r') {
            return index;
        }
        ++index;
    }
}

void ListView::add_item(std::unique_ptr<ListItem> item, bool refresh) {
    if (item == nullptr) {
        return;
    }
    if (items.size() == INT32_MAX) {
        throw_runtime_exception("Too many items");
    }
    items.push_back(std::move(item));
    if (refresh) {
        layout();
    }
}

std::int32_t ListView::rounded_line_spacing() const {
    if (main_font == nullptr) {
        return 0;
    }
    auto const line_spacing = main_font->line_spacing();
    return static_cast<std::int32_t>(line_spacing + (line_spacing < 0.0f ? -0.49999988f : 0.5f));
}

std::int32_t ListView::minimum_info_line_height() const {
    auto height = rounded_line_spacing() * 2;
    if (info_font != nullptr) {
        height = static_cast<std::int32_t>(info_font->height() + static_cast<float>(height));
    }
    return height;
}

void ListView::layout() {
    std::int32_t width = 0;
    std::int32_t height = 0;
    if (main_font != nullptr) {
        auto const horizontal = has_flag(flags, ListFlag::horizontal);
        auto const minimum_info_height = minimum_info_line_height();
        auto const text_spacing = static_cast<std::int32_t>(std::ceil(5.0f * scale())) * 2;
        std::wstring wide;
        std::int32_t horizontal_cursor = 0;
        std::int32_t vertical_cursor = 0;
        for (auto const& item : items) {
            auto const text_width = main_font->text_width(item->wide_text.data(), item->wide_text.size());
            auto const text_height = main_font->height();
            auto element = item->selected ? item->retained_selected_image() : item->retained_image();
            auto content_width = static_cast<std::int32_t>(std::ceil(text_width));
            auto const text_line_height = static_cast<std::int32_t>(text_height);
            std::int32_t element_width = 0;
            std::int32_t item_height = 0;
            if (element.get() != nullptr) {
                auto* const proxy = static_cast<ImageProxy*>(element.get());
                auto const size = proxy->image_size();
                element_width = size.width;
                item_height = item_insets.top + item_insets.bottom + std::max(text_line_height, size.height);
                auto const* const element_text = minimum_info_height > item_height ? nullptr : proxy->text();
                if (element_text != nullptr) {
                    assign_wide_from_utf8(wide, element_text);
                    if (info_font != nullptr) {
                        auto const info_width = static_cast<std::int32_t>(std::ceil(info_font->text_width(wide.data(), line_end_index(wide))));
                        content_width = std::max(content_width, info_width);
                    }
                }
            } else {
                item_height = item_insets.top + item_insets.bottom + text_line_height;
            }
            auto const padded = content_width == 0 ? 0 : content_width + text_spacing;
            auto const item_width = item_insets.left + item_insets.right + element_width + padded;
            item->rect.x = horizontal_cursor;
            item->rect.y = vertical_cursor;
            item->rect.width = item_width;
            item->rect.height = item_height;
            if (!horizontal) {
                width = item_width > width ? item_width : width;
                height += item->rect.height;
                vertical_cursor = height;
            } else {
                height = item_height > height ? item_height : height;
                width += item->rect.width;
                horizontal_cursor = width;
            }
        }
    }
    set_preferred_size(width, height);
    invalidate_area(nullptr);
    if (selection_changed) {
        notify_selection_changed();
    }
}

bool ListView::accepts_focus() {
    if (!is_enabled()) {
        return false;
    }
    return !items.empty();
}

std::int32_t ListView::selected_index() const {
    auto const count = static_cast<std::int32_t>(items.size());
    if (count < 1) {
        return -1;
    }
    for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        if (items[index]->selected) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

void ListView::focus_lost(FocusReason) {
    if (has_flag(flags, ListFlag::confirms_on_focus_lost)) {
        fire_selection_confirmed();
        return;
    }
    invalidate_area(nullptr);
}

void ListView::fire_selection_confirmed() {
    fire_simple_event(ViewEvent::selection_confirmed, 0);
}

ListItem* ListView::item(std::int32_t index) const {
    return items[static_cast<std::size_t>(index)].get();
}

void ListView::set_selection_mode(SelectMode mode) {
    auto const single = mode == SelectMode::single ? ListFlag::single_selection : ListFlag{};
    auto const multiple = mode == SelectMode::multiple ? ListFlag::multiple_selection : ListFlag{};
    flags = (flags & ~(ListFlag::single_selection | ListFlag::multiple_selection)) | single | multiple;
    layout();
}

void ListView::set_horizontal(bool horizontal) {
    flags = with_flag(flags, ListFlag::horizontal, horizontal);
    layout();
}

void ListView::set_integer_value(std::int32_t index) {
    auto const current_flags = flags;
    if (!has_flag(current_flags, ListFlag::single_selection)) {
        View::set_integer_value(index);
        return;
    }
    auto const count = static_cast<std::int32_t>(items.size());
    auto requested = index > -2 && count > index ? index : -1;
    auto const selected = requested < count ? requested : -1;
    auto changed = false;
    if (count <= 0) {
        changed = selected != -1;
    } else {
        changed = selected_index() != selected;
        for (auto position = 0; position < count; ++position) {
            auto* const entry = items[position].get();
            auto const should_select = position == selected;
            if (should_select == (entry->selected)) {
                continue;
            }
            entry->selected = should_select;
            changed = true;
        }
    }
    if (has_flag(current_flags, ListFlag::remembers_anchor)) {
        anchor_index = selected;
    }
    if (changed) {
        selection_changed = true;
    }
    layout();
}

std::int32_t ListView::integer_value() const {
    if (!has_flag(flags, ListFlag::single_selection)) {
        return View::integer_value();
    }
    return selected_index();
}

void ListView::set_item_insets(Insets const* insets) {
    item_insets = *insets;
    layout();
}

void ListView::notify_selection_changed() {
    auto const index = has_flag(flags, ListFlag::single_selection) ? selected_index() : -1;
    selection_changed = false;
    Variant first;
    Variant second;
    fire_event(ViewEvent::selection_changed, index, first, second);
}

void ListView::scroll_item_visible(std::int32_t index) {
    if (index < 0) {
        return;
    }
    if (static_cast<std::int32_t>(items.size()) <= index) {
        return;
    }
    scroll_rect_visible(&items[static_cast<std::uint32_t>(index)]->rect);
}

void ListView::set_main_font(char const* style) {
    auto font = skin_font(skin(), style, false, 0);
    main_font = std::move(font);
    layout();
}

void ListView::set_info_font(char const* style) {
    auto font = skin_font(skin(), style, false, 0);
    info_font = std::move(font);
    layout();
}

void ListView::set_keeps_selection(bool enabled) {
    flags = with_flag(flags, ListFlag::keeps_selection, enabled);
}

void ListView::set_wide_selection(bool enabled) {
    flags = with_flag(flags, ListFlag::wide_selection, enabled);
    layout();
}

void ListView::set_selected_index(std::int32_t index, bool update) {
    auto const count = static_cast<std::int32_t>(items.size());
    auto const target = count > index && index > -2 ? index : -1;
    auto changed = false;
    if (has_flag(flags, ListFlag::single_selection)) {
        auto current = -1;
        for (std::int32_t position = 0; position < count; ++position) {
            if (items[position]->selected) {
                current = position;
                break;
            }
        }
        changed = current != target;
    }
    for (std::int32_t position = 0; position < count; ++position) {
        auto* const entry = items[position].get();
        auto const should_select = position == target;
        if (should_select == (entry->selected)) {
            continue;
        }
        entry->selected = should_select;
        changed = true;
    }
    if (has_flag(flags, ListFlag::remembers_anchor)) {
        anchor_index = target;
    }
    if (changed) {
        selection_changed = true;
    }
    if (update) {
        layout();
    }
}

void ListView::add_separator(bool update) {
    auto item = std::make_unique<ListItem>();
    item->separator = true;
    add_item(std::move(item), update);
}

ListItem* ListView::add_text_item(char const* text, bool update) {
    add_item(create_list_item(text), update);
    return items[static_cast<std::int32_t>(items.size() - 1)].get();
}

void ListView::insert_item(std::unique_ptr<ListItem> item, std::int32_t index, bool update) {
    if (item == nullptr) {
        return;
    }
    if (index < 0 || items.size() < static_cast<std::uint32_t>(index)) {
        throw_runtime_exception("Invalid index");
    }
    if (items.size() == static_cast<std::uint32_t>(index)) {
        add_item(std::move(item), update);
        return;
    }
    items.insert(items.begin() + index, std::move(item));
    if (update) {
        layout();
    }
}

void ListView::remove_item(std::int32_t index, bool update) {
    if (index >= 0 && static_cast<std::uint32_t>(index) < items.size()) {
        auto* const removed = items[static_cast<std::size_t>(index)].get();
        if (removed->selected) {
            removed->selected = false;
            selection_changed = true;
        }
        items.erase(items.begin() + index);
    }
    anchor_index = -1;
    if (update) {
        layout();
    }
}

void ListView::clear_items(bool update) {
    for (auto const& entry : items) {
        if (entry->selected) {
            entry->selected = false;
            selection_changed = true;
        }
    }
    items.clear();
    anchor_index = -1;
    if (update) {
        layout();
    }
}

std::int32_t ListView::selected_indices(std::vector<std::int32_t>* indices) {
    auto const total = static_cast<std::int32_t>(items.size());
    std::int32_t count = 0;
    if (indices == nullptr) {
        for (std::int32_t position = 0; position < total; ++position) {
            count += items[position]->selected;
        }
        return count;
    }
    indices->clear();
    for (std::int32_t position = 0; position < total; ++position) {
        if (!items[position]->selected) {
            continue;
        }
        ++count;
        indices->push_back(position);
    }
    return count;
}

namespace {
constexpr std::uint32_t type_ahead_timeout = 0x579;

constexpr std::size_t TYPE_AHEAD_LIMIT = 0x3e9;

constexpr std::int32_t TEXT_INSET = 5;

constexpr float ANGLE_FORWARD_LIMIT = 0.9424779f;
}

bool ListView::deselect_range(std::int32_t from, std::int32_t to) {
    auto changed = false;
    for (auto position = from; position < to; ++position) {
        auto* const entry = items[position].get();
        if (!entry->selected) {
            continue;
        }
        entry->selected = false;
        changed = true;
    }
    return changed;
}

bool ListView::select_only(std::int32_t count, std::int32_t index) {
    auto* const target = items[index].get();
    auto changed = !target->selected;
    target->selected = true;
    for (std::int32_t position = 0; position < count; ++position) {
        if (position == index) {
            continue;
        }
        auto* const entry = items[position].get();
        if (!entry->selected) {
            continue;
        }
        entry->selected = false;
        changed = true;
    }
    return changed;
}

bool ListView::extend_selection(std::int32_t count, std::int32_t index) {
    auto selected_before = false;
    auto selected_after = false;
    for (std::int32_t position = 0; position < count; ++position) {
        if (!items[position]->selected) {
            continue;
        }
        if (position < index) {
            selected_before = true;
        } else if (position > index) {
            selected_after = true;
        }
    }
    auto changed = false;
    if (selected_before || !selected_after) {
        changed = deselect_range(index + 1, count);
        auto position = index - 1;
        for (; position >= 0; --position) {
            auto* const entry = items[position].get();
            if (entry->selected) {
                break;
            }
            entry->selected = true;
            changed = true;
        }
        if (position >= 1 && deselect_range(0, position)) {
            changed = true;
        }
    } else {
        changed = deselect_range(0, index);
        auto position = index + 1;
        for (; position < count; ++position) {
            auto* const entry = items[position].get();
            if (entry->selected) {
                break;
            }
            entry->selected = true;
            changed = true;
        }
        if (position + 1 < count && deselect_range(position + 1, count)) {
            changed = true;
        }
    }
    auto* const target = items[index].get();
    if (!target->selected) {
        target->selected = true;
        changed = true;
    }
    return changed;
}

bool ListView::assign_exclusive_selection(std::int32_t count, std::int32_t index) {
    auto changed = false;
    for (std::int32_t position = 0; position < count; ++position) {
        auto* const entry = items[position].get();
        auto const should_select = position == index;
        if (should_select == (entry->selected)) {
            continue;
        }
        entry->selected = should_select;
        changed = true;
    }
    return changed;
}

ListView::~ListView() = default;

void ListView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    auto main = style->find_font("mainfont");
    main_font = std::move(main);
    auto info = style->find_font("infofont");
    info_font = std::move(info);
    style->find_insets("itemInsets", &item_insets, true);
}

void ListView::focus_gained(FocusReason) {
    auto const count = static_cast<std::int32_t>(items.size());
    if (count < 1) {
        return;
    }
    for (std::int32_t position = 0; position < count; ++position) {
        if (items[position]->selected) {
            return;
        }
    }
    set_selected_index(0, true);
}

Rect ListView::visible_screen_rect() const {
    auto const selected = selected_index();
    if (selected >= 0) {
        auto const item_rect = items[selected]->rect;
        Rect visible;
        Rect clipped;
        if (visible_rect(&visible) && item_rect.intersect(visible, &clipped)) {
            Point const origin = {.x = clipped.x, .y = clipped.y};
            Point screen;
            view_to_screen(&origin, &screen);
            clipped.x = screen.x;
            clipped.y = screen.y;
            return clipped;
        }
    }
    return View::visible_screen_rect();
}

std::int32_t ListView::item_index_at(Point const* point, bool include_separators) const {
    auto const horizontal = has_flag(flags, ListFlag::horizontal);
    auto const coordinate = horizontal ? point->x : point->y;
    if (coordinate < 0) {
        return -1;
    }
    auto const count = static_cast<std::int32_t>(items.size());
    if (count < 1) {
        return -1;
    }
    std::int32_t start = 0;
    for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        auto* const entry = items[index].get();
        auto const end = (horizontal ? entry->rect.width : entry->rect.height) + start;
        if (coordinate >= start && coordinate < end) {
            if (include_separators || !entry->separator) {
                return static_cast<std::int32_t>(index);
            }
            return -1;
        }
        start = end;
    }
    return -1;
}

void ListView::fire_item_double_clicked(std::int32_t index) {
    fire_simple_event(ViewEvent::item_double_clicked, index);
}

void ListView::fire_item_clicked(MouseButton button, std::int32_t index) {
    if (button == MouseButton::right) {
        fire_simple_event(ViewEvent::item_secondary_clicked, index);
        return;
    }
    if (button == MouseButton::left) {
        fire_simple_event(ViewEvent::item_primary_clicked, index);
    }
}

bool ListView::mouse_moved(Point const* point) {
    auto const enabled = is_enabled();
    if (!enabled) {
        set_tooltip("");
        return enabled;
    }
    auto const index = item_index_at(point, false);
    set_tooltip(index == -1 ? std::string() : items[static_cast<std::size_t>(index)]->tooltip);
    if (!has_flag(flags, ListFlag::single_selection) || !has_flag(flags, ListFlag::remembers_anchor) || index == anchor_index) {
        return enabled;
    }
    anchor_index = index;
    invalidate_area(nullptr);
    return enabled;
}

bool ListView::mouse_double_click(MouseButton button, Point const* point) {
    auto const enabled = is_enabled();
    if (button != MouseButton::left || !enabled) {
        return enabled;
    }
    auto const index = item_index_at(point, false);
    if (index != -1) {
        fire_item_double_clicked(index);
    }
    return enabled;
}

bool ListView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) {
    auto const enabled = is_enabled();
    if (!enabled) {
        return enabled;
    }
    auto const confirms_on_focus_lost = has_flag(flags, ListFlag::confirms_on_focus_lost);
    auto const held = *modifiers;
    if (button == MouseButton::left && down && !has_focus()) {
        set_focused(true);
    }
    if (main_font == nullptr) {
        return enabled;
    }
    if (button != MouseButton::left && button != MouseButton::right) {
        return enabled;
    }
    if (!down && !confirms_on_focus_lost) {
        return enabled;
    }
    auto const index = item_index_at(point, false);
    auto const current_flags = flags;
    auto const count = static_cast<std::int32_t>(items.size());
    if (index == -1) {
        if (has_flag(current_flags, ListFlag::single_selection) && has_flag(current_flags, ListFlag::keeps_selection)) {
            return enabled;
        }
        if (count < 1) {
            fire_item_clicked(button, -1);
            return enabled;
        }
        auto changed = false;
        for (auto const& entry : items) {
            if (!entry->selected) {
                continue;
            }
            entry->selected = false;
            changed = true;
        }
        if (changed) {
            invalidate_area(nullptr);
        }
        fire_item_clicked(button, -1);
        if (changed) {
            notify_selection_changed();
        }
        return enabled;
    }
    if (has_flag(current_flags, ListFlag::multiple_selection)) {
        auto* const item = items[index].get();
        auto changed = true;
        if (has_flag(held, KeyModifier::command)) {
            item->selected = !item->selected;
        } else if (has_flag(held, KeyModifier::shift)) {
            changed = extend_selection(count, index);
        } else {
            changed = select_only(count, index);
        }
        invalidate_area(nullptr);
        fire_item_clicked(button, index);
        if (changed) {
            notify_selection_changed();
        }
        return enabled;
    }
    if (has_flag(current_flags, ListFlag::single_selection)) {
        auto* const item = items[index].get();
        if (item->selected && has_flag(held, KeyModifier::command) && !has_flag(current_flags, ListFlag::keeps_selection)) {
            item->selected = false;
            invalidate_area(nullptr);
            fire_item_clicked(button, index);
            notify_selection_changed();
            return enabled;
        }
        auto const changed = assign_exclusive_selection(count, index);
        if (changed) {
            invalidate_area(nullptr);
        }
        fire_item_clicked(button, index);
        if (changed) {
            notify_selection_changed();
        }
        return enabled;
    }
    fire_item_clicked(button, -1);
    return enabled;
}

bool ListView::character_typed(std::uint32_t character) {
    if (character == 9) {
        return false;
    }
    if (!has_flag(flags, ListFlag::single_selection)) {
        return false;
    }
    std::wstring lowered_text;
    auto const now = static_cast<std::uint32_t>(System::milliseconds());
    auto& typed = type_ahead;
    if ((!typed.empty() && now - type_ahead_time >= type_ahead_timeout) || typed.size() >= TYPE_AHEAD_LIMIT) {
        typed.clear();
    }
    UnicodeCharacter const typed_character = {.value = character};
    auto const stored = typed_character.is_upper() ? typed_character.to_lower() : character;
    typed.push_back(static_cast<wchar_t>(stored));
    type_ahead_time = now;
    auto const count = static_cast<std::int32_t>(items.size());
    if (count < 1) {
        return false;
    }
    auto matched_index = -1;
    for (std::int32_t position = 0;; ++position) {
        auto const* const item = items[position].get();
        auto matched = false;
        if (!item->selected) {
            lowered_text = item->wide_text;
            lowercase_wide(lowered_text);
            if (starts_with_wide(lowered_text.c_str(), typed.c_str())) {
                if (position < static_cast<std::int32_t>(items.size())) {
                    scroll_rect_visible(&items[position]->rect);
                }
                matched = true;
                matched_index = position;
            }
        }
        if (matched || position == count - 1) {
            break;
        }
    }
    if (matched_index == -1) {
        return false;
    }
    auto const total = static_cast<std::int32_t>(items.size());
    for (std::int32_t position = 0; position < total; ++position) {
        items[position]->selected = position == matched_index;
    }
    invalidate_area(nullptr);
    notify_selection_changed();
    return true;
}

bool ListView::key_down(KeyCode key, std::int32_t, KeyAction action) {
    auto const alt_pressed = is_key_pressed(KeyCode::alt);
    auto const step = [&](SelectionStep direction) {
        move_selection(direction, false);
        if (static_cast<std::int32_t>(items.size()) < 1) {
            return false;
        }
        if (selected_index() == -1) {
            set_selected_index(0, true);
            scroll_item_visible(0);
        }
        return true;
    };
    auto const horizontal = has_flag(flags, ListFlag::horizontal);
    switch (key) {
    case KeyCode::up:
        if (action == KeyAction::released || horizontal) {
            return false;
        }
        return step(SelectionStep::previous);
    case KeyCode::down:
        if (action == KeyAction::released || horizontal) {
            return false;
        }
        return step(SelectionStep::next);
    case KeyCode::left:
        if (action == KeyAction::released || !horizontal) {
            return false;
        }
        return step(SelectionStep::previous);
    case KeyCode::right:
        if (action == KeyAction::released || !horizontal) {
            return false;
        }
        return step(SelectionStep::next);
    case KeyCode::enter:
    case KeyCode::return_key: {
        if (has_flag(flags, ListFlag::confirms_on_focus_lost)) {
            auto const hovered = anchor_index;
            if (hovered < 0 || hovered >= static_cast<std::int32_t>(items.size())) {
                return false;
            }
            if (action != KeyAction::pressed) {
                return true;
            }
            auto changed = false;
            if (has_flag(flags, ListFlag::single_selection)) {
                changed = selected_index() != hovered;
            }
            if (assign_exclusive_selection(static_cast<std::int32_t>(items.size()), hovered)) {
                changed = true;
            }
            if (changed) {
                selection_changed = true;
            }
            layout();
            fire_item_clicked(alt_pressed ? MouseButton::right : MouseButton::left, hovered);
            return true;
        }
        if (!has_focus()) {
            return false;
        }
        if (!has_flag(flags, ListFlag::single_selection)) {
            return false;
        }
        auto const selected = selected_index();
        if (selected == -1) {
            return false;
        }
        if (action == KeyAction::pressed) {
            fire_item_double_clicked(selected);
        }
        return true;
    }
    case KeyCode::escape:
        if (!has_flag(flags, ListFlag::confirms_on_focus_lost)) {
            return false;
        }
        fire_selection_confirmed();
        return true;
    default:
        return false;
    }
}

bool ListView::navigate(NavigationEvent const* event) {
    if (!has_focus()) {
        return false;
    }
    if (!is_enabled()) {
        return false;
    }
    auto const popup = has_flag(flags, ListFlag::confirms_on_focus_lost);
    auto const settle = [&] {
        if (static_cast<std::int32_t>(items.size()) >= 1 && selected_index() == -1) {
            set_selected_index(0, true);
            scroll_item_visible(0);
        }
        return true;
    };
    auto const step_previous = [&] {
        if (!popup && selected_index() == 0) {
            return true;
        }
        move_selection(SelectionStep::previous, popup);
        warp_pointer_to_focus_view();
        return settle();
    };
    auto const step_next = [&] {
        if (!popup) {
            auto const count = static_cast<std::int32_t>(items.size());
            auto last_selected = -1;
            for (auto position = count - 1; position >= 0; --position) {
                if (items[position]->selected) {
                    last_selected = position;
                    break;
                }
            }
            if (last_selected == count - 1) {
                return true;
            }
        }
        move_selection(SelectionStep::next, popup);
        warp_pointer_to_focus_view();
        return settle();
    };
    switch (event->command) {
    case NavigationCommand::select: {
        if (event->pressed != NavigationPressState::pressed) {
            return false;
        }
        if (popup) {
            auto const hovered = anchor_index;
            if (hovered < 0 || hovered >= static_cast<std::int32_t>(items.size())) {
                return false;
            }
            set_selected_index(hovered, true);
            fire_item_clicked(MouseButton::left, hovered);
            return true;
        }
        if (!has_focus()) {
            return false;
        }
        if (!has_flag(flags, ListFlag::single_selection)) {
            return false;
        }
        auto const screen = GuiPointerState::current_position();
        Point local;
        screen_to_view(&screen, &local);
        auto const index = item_index_at(&local, false);
        if (index == -1) {
            return false;
        }
        if (selected_index() != index) {
            set_selected_index(index, true);
            return true;
        }
        fire_item_double_clicked(index);
        return true;
    }
    case NavigationCommand::cancel:
        if (!popup) {
            return false;
        }
        if (event->pressed == NavigationPressState::pressed) {
            fire_selection_confirmed();
        }
        return true;
    case NavigationCommand::context: {
        if (event->pressed != NavigationPressState::pressed || popup) {
            return false;
        }
        if (!has_focus()) {
            return false;
        }
        if (!has_flag(flags, ListFlag::single_selection)) {
            return false;
        }
        auto const selected = selected_index();
        if (selected == -1) {
            return false;
        }
        fire_item_clicked(MouseButton::right, selected);
        return true;
    }
    case NavigationCommand::up:
        if (event->pressed == NavigationPressState::released) {
            return true;
        }
        return step_previous();
    case NavigationCommand::down:
        if (event->pressed == NavigationPressState::released) {
            return true;
        }
        return step_next();
    case NavigationCommand::stick_step: {
        if (event->pressed == NavigationPressState::released) {
            return false;
        }
        auto const angle_magnitude = std::fabs(event->angle);
        if (angle_magnitude < ANGLE_FORWARD_LIMIT) {
            return step_previous();
        }
        if (angle_magnitude > engine::radians(126.0f)) {
            return step_next();
        }
        return false;
    }
    default:
        return false;
    }
}

void ListView::move_selection(SelectionStep direction, bool wraps) {
    if (!has_flag(flags, ListFlag::single_selection | ListFlag::multiple_selection)) {
        return;
    }
    if (is_key_pressed(System::shortcut_modifier_key())) {
        return;
    }
    auto const count = static_cast<std::int32_t>(items.size());
    if (count == 0) {
        return;
    }
    auto const extend = is_key_pressed(KeyCode::shift) && has_flag(flags, ListFlag::multiple_selection);
    auto const clear_selected_except = [&](std::int32_t kept) {
        for (std::int32_t position = 0; position < count; ++position) {
            if (position == kept) {
                continue;
            }
            auto* const entry = items[position].get();
            if (!entry->selected) {
                continue;
            }
            entry->selected = false;
            selection_changed = true;
        }
    };
    auto const clear_selected_range = [&](std::int32_t from, std::int32_t to) {
        for (auto position = from; position < to; ++position) {
            auto* const entry = items[position].get();
            if (!entry->selected) {
                continue;
            }
            entry->selected = false;
            selection_changed = true;
        }
    };
    auto const finish = [&] {
        layout();
        auto const total = static_cast<std::int32_t>(items.size());
        if (total < 1) {
            return;
        }
        auto index = -1;
        if (direction == SelectionStep::previous) {
            for (std::int32_t position = 0; position < total; ++position) {
                if (items[position]->selected) {
                    index = position;
                    break;
                }
            }
            if (index == -1) {
                return;
            }
        } else {
            for (auto position = total - 1; position >= 0; --position) {
                if (items[position]->selected) {
                    index = position;
                    break;
                }
            }
            if (index == -1) {
                return;
            }
        }
        if (index < 1 || total <= index) {
            return;
        }
        scroll_rect_visible(&items[index]->rect);
    };
    auto const apply_target = [&](std::int32_t target) {
        auto const current_flags = flags;
        auto changed = false;
        if (has_flag(current_flags, ListFlag::single_selection)) {
            changed = selected_index() != target;
        }
        if (assign_exclusive_selection(count, target)) {
            changed = true;
        }
        if (has_flag(current_flags, ListFlag::remembers_anchor)) {
            anchor_index = target;
        }
        if (changed) {
            selection_changed = true;
        }
        finish();
    };
    if (direction == SelectionStep::previous) {
        auto first = -1;
        for (std::int32_t position = 0; position < count; ++position) {
            if (items[position]->selected) {
                first = position;
                break;
            }
        }
        if (first == -1 || first == 0) {
            if (!wraps || extend || first != 0) {
                return;
            }
            auto const last = count - 1;
            clear_selected_except(last);
            set_selected_index(last, false);
            finish();
            return;
        }
        if (extend) {
            std::int64_t offset = 0;
            auto reached_end = false;
            for (;;) {
                if (first + offset + 1 >= count - 1) {
                    reached_end = true;
                    break;
                }
                auto* const entry = items[first + 1 + offset].get();
                ++offset;
                if (!entry->selected) {
                    break;
                }
            }
            if (!reached_end) {
                auto const gap = static_cast<std::int32_t>(first + offset);
                if (gap + 1 < count) {
                    clear_selected_range(gap + 1, count);
                }
            }
        } else {
            clear_selected_except(first - 1);
        }
        apply_target(first - 1);
        return;
    }
    auto last = -1;
    for (auto position = count - 1; position >= 0; --position) {
        if (items[position]->selected) {
            last = position;
            break;
        }
    }
    if (last == -1 || count - 1 <= last) {
        if (!wraps || extend || last == 1 || last != count - 1) {
            return;
        }
        if (count - 1 != 0) {
            clear_selected_range(1, count);
        }
        set_selected_index(0, false);
        finish();
        return;
    }
    if (!extend) {
        clear_selected_except(last + 1);
    } else {
        auto lower = last;
        while (lower >= 2) {
            --lower;
            if (!items[lower]->selected) {
                clear_selected_range(0, lower);
                break;
            }
        }
    }
    apply_target(last + 1);
}

void ListView::paint(Graphics* graphics) {
    draw_skin(graphics, nullptr);
    auto const count = static_cast<std::uint32_t>(items.size());
    if (count == 0 || main_font == nullptr) {
        return;
    }
    auto const text_spacing = static_cast<std::int32_t>(std::ceil(5.0f * scale()));
    auto const dark_skin = is_dark_skin();
    auto const list_flags = flags;
    auto const font_height = rounded_line_spacing();
    auto const minimum_info_height = minimum_info_line_height();
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    auto const hover = anchor_index;
    auto const info_color = dark_skin ? 0xff808080 : 0xff404040;
    std::int32_t cursor_x = 0;
    std::int32_t cursor_y = 0;
    auto needs_layout = false;
    auto const horizontal = has_flag(list_flags, ListFlag::horizontal);
    auto const wide_selection = has_flag(list_flags, ListFlag::wide_selection);
    GUIRectElementObject* const selection_element = selection.get();
    for (std::uint32_t index = 0; index != count; ++index) {
        auto* const item = items[index].get();
        auto candidate = false;
        if (hover == -1) {
            candidate = item->selected;
        } else {
            candidate = index == static_cast<std::uint32_t>(anchor_index);
        }
        auto const highlighted = candidate && !item->separator;
        IntrusivePointer<RefObject> element;
        if (highlighted) {
            if (horizontal) {
                selection_element->rect.x = cursor_x;
                selection_element->rect.y = 0;
                selection_element->rect.width = item->rect.width;
                selection_element->rect.height = wide_selection ? rect.height : item->rect.height;
            } else {
                selection_element->rect.x = 0;
                selection_element->rect.y = cursor_y;
                selection_element->rect.width = wide_selection ? rect.width : item->rect.width;
                selection_element->rect.height = item->rect.height;
            }
            auto* const selection_object = selection.get();
            selection_object->focused = has_focus() && window->active != 0 && is_application_active() ? 1 : 0;
            selection_element->paint(graphics);
            element = item->retained_selected_image();
        } else {
            element = item->retained_image();
        }
        auto text_x = item_insets.left + cursor_x;
        auto const top_inset = item_insets.top;
        auto text_offset = top_inset;
        char const* info_text = nullptr;
        if (element.get() != nullptr) {
            auto* const proxy = static_cast<ImageProxy*>(element.get());
            auto const size = proxy->image_size();
            text_x = text_x + text_spacing + item_insets.right + size.width;
            auto const element_difference = font_height - size.height;
            auto element_offset = top_inset + half_toward_zero(element_difference);
            auto const text_difference = size.height - font_height;
            if (text_difference >= 0) {
                element_offset = top_inset;
            }
            text_offset = size.height <= font_height ? top_inset : top_inset + half_toward_zero(text_difference);
            auto const element_y = size.height <= font_height ? element_offset : top_inset;
            auto const element_x = item_insets.left + cursor_x;
            auto const draw_y = element_y + cursor_y;
            Rect const element_rect = {.x = element_x, .y = draw_y, .width = size.width, .height = size.height};
            if (graphics->visible_part(&element_rect, nullptr)) {
                auto const was_resolved = proxy->resolved;
                if (!was_resolved) {
                    proxy->update();
                }
                auto const proxy_bitmap = proxy->bitmap();
                auto* const bitmap = proxy_bitmap.get();
                if (bitmap != nullptr) {
                    if (!was_resolved) {
                        needs_layout = true;
                    }
                    auto const blended = highlighted ? item->selected_image_blended : item->image_blended;
                    auto const previous_mode = graphics->set_blend_mode(blended ? BlendMode::alpha_blend : BlendMode::copy_keeping_alpha);
                    if (bitmap->size.width == size.width && bitmap->size.height == size.height) {
                        graphics->draw_bitmap_region(element_x, draw_y, bitmap, 0, 0, size.width, size.height);
                    } else {
                        graphics->draw_bitmap_scaled(element_x, draw_y, size.width, size.height, false, false, bitmap, 0, 0, bitmap->size.width,
                                                     bitmap->size.height);
                    }
                    graphics->set_blend_mode(previous_mode);
                }
            }
            if (graphics->visible_part(&item->rect, nullptr)) {
                info_text = proxy->text();
            }
        } else {
            text_x += TEXT_INSET;
        }
        auto const has_text = main_font != nullptr && !item->wide_text.empty();
        if (item->separator) {
            graphics->set_color(0xff808080);
            if (horizontal) {
                auto const line_x = cursor_x + half_toward_zero(item->rect.width);
                graphics->draw_line(line_x, 0, line_x, rect.height);
            } else if (has_text) {
                auto const text_y = text_offset + cursor_y;
                graphics->draw_line(0, text_y, rect.width, text_y);
                graphics->set_color(foreground_color);
                graphics->set_font(main_font.get());
                graphics->draw_wide_text(text_x, text_y, LabelAlignment::start, LabelAlignment::start, item->wide_text.data(),
                                         item->wide_text.size());
            } else {
                auto const line_y = cursor_y + half_toward_zero(item->rect.height);
                graphics->draw_line(0, line_y, rect.width, line_y);
            }
        } else if (has_text) {
            graphics->set_color(highlighted ? 0xffffffff : foreground_color);
            graphics->set_font(main_font.get());
            graphics->draw_wide_text(text_x, text_offset + cursor_y, LabelAlignment::start, LabelAlignment::start, item->wide_text.data(),
                                     item->wide_text.size());
        }
        if (minimum_info_height <= item->rect.height && info_font != nullptr && info_text != nullptr && *info_text != '\0') {
            std::wstring info;
            assign_wide_from_utf8(info, info_text);
            auto const length = line_end_index(info);
            if (length != 0) {
                graphics->set_color(highlighted ? 0xffbfbfbf : info_color);
                graphics->set_font(info_font.get());
                graphics->draw_wide_text(text_x, cursor_y + font_height + text_offset, LabelAlignment::start, LabelAlignment::start, info.data(),
                                         length);
            }
        }
        if (graphics->visible_part(&item->rect, nullptr) && item_painter) {
            item_painter(graphics, this, item);
        }
        if (horizontal) {
            cursor_x += item->rect.width;
        } else {
            cursor_y += item->rect.height;
        }
    }
    if (needs_layout) {
        layout();
    }
}

ListView::ListView(ListFlag options) : flags(options) {
    selection.reset(new SelectionGUIRectElementObject());
    set_enabled_when_active(true);
    View::flags |= static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
}

char const* ListView::skin_class_name() const {
    return "listView";
}

ListView* ListView::as_list_view() {
    return this;
}
}
