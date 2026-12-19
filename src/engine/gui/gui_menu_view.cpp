#include "engine/gui/gui_menu_view.hpp"

#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace engine::gui {

namespace {

constexpr std::array<char const*, 5> TEXT_COLOR_NAMES = {"colorText0", "colorText1", "colorText2", "colorText3", "colorText4"};

}

void MenuView::fire_menu_event(ViewEvent type, std::int32_t argument) {
    fire_event(type, argument, Variant{}, Variant{});
}

void MenuView::select_previous_item() {
    auto* const menu = this->menu.get();
    if (menu == nullptr) {
        return;
    }
    auto const count = static_cast<std::int32_t>(menu->items.size());
    auto const selected = menu->selected_index();
    auto const start = selected == -1 ? count : selected;
    for (auto position = start - 1; position >= 0; --position) {
        if (menu->items[static_cast<std::size_t>(position)]->is_selectable()) {
            set_highlighted(position);
            return;
        }
    }
    if (count < 1) {
        return;
    }
    for (auto position = count - 1; position >= 0; --position) {
        if (menu->items[static_cast<std::size_t>(position)]->is_selectable()) {
            set_highlighted(position);
            return;
        }
    }
}

void MenuView::paint_item_text(Graphics* graphics, MenuItem* item, bool has_icon) const {
    auto const enabled = item->enabled;
    auto const& rect = item->rect;
    auto const text_x = scaled(0x15) + rect.x;
    auto const text_y = item_insets.top + rect.y;
    auto const right_x = rect.width + rect.x - scaled(8);
    auto const& name = item->text.wide;
    auto const& shortcut = item->shortcut_text.wide;
    auto const draw_name = [&](std::int32_t x, std::int32_t y) {
        graphics->draw_wide_text(x, y, LabelAlignment::start, LabelAlignment::start, name.data(), name.size());
    };
    auto const draw_shortcut = [&](std::int32_t x, std::int32_t y) {
        graphics->draw_wide_text(x, y, LabelAlignment::end, LabelAlignment::start, shortcut.data(), shortcut.size());
    };
    auto const selected = item->selected;
    if (item->checked && has_icon) {
        graphics->set_color(text_colors[1]);
        draw_name(text_x, text_y);
        draw_shortcut(right_x, text_y);
        return;
    }
    if (selected) {
        graphics->set_color(text_colors[enabled ? 1 : 2]);
        draw_name(text_x, text_y);
        draw_shortcut(right_x, text_y);
        return;
    }
    if (enabled) {
        graphics->set_color(text_colors[0]);
        draw_name(text_x, text_y);
        draw_shortcut(right_x, text_y);
        return;
    }
    graphics->set_color(text_colors[3]);
    auto const name_shadow_x = integer_scale();
    auto const name_shadow_y = integer_scale();
    draw_name(name_shadow_x + text_x, name_shadow_y + text_y);
    auto const shortcut_shadow_x = integer_scale();
    auto const shortcut_shadow_y = integer_scale();
    draw_shortcut(shortcut_shadow_x + right_x, shortcut_shadow_y + text_y);
    graphics->set_color(text_colors[4]);
    draw_name(text_x, text_y);
    draw_shortcut(right_x, text_y);
}

char const* MenuView::skin_class_name() const {
    return "menuView";
}

bool MenuView::accepts_focus() {
    return true;
}

MenuView::MenuView(MenuItemMenu* shown_menu, bool shown_as_submenu)
    : menu(IntrusivePointer<MenuItemMenu>::retained(shown_menu)), submenu(shown_as_submenu) {
    flags |= static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
    update_layout();
}

MenuView::~MenuView() = default;

IntrusivePointer<MenuView> create_menu_view(MenuItemMenu* menu, bool submenu) {
    return IntrusivePointer<MenuView>{new MenuView(menu, submenu)};
}

void MenuView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    auto loaded_font = style->find_font("font");
    font = std::move(loaded_font);
    style->find_insets("borderInsets", &border_insets, true);
    style->find_insets("itemInsets", &item_insets, true);
    style->find_integer("separatorHeight", &separator_height, true);
    style->find_integer("shortcutOffset", &shortcut_offset, true);
    style->find_integer("iconSize", &icon_size, true);
    for (std::size_t index = 0; index < text_colors.size(); ++index) {
        style->find_color(TEXT_COLOR_NAMES[index], &text_colors[index]);
    }
}

void MenuView::update_layout() {
    auto const left = border_insets.left;
    auto top = border_insets.top;
    std::int32_t content_width = 0;
    if (font != nullptr && menu != nullptr) {
        std::string shortcut;
        auto const count = static_cast<std::int32_t>(menu->items.size());
        if (count >= 1) {
            std::int32_t name_width = 0;
            std::int32_t shortcut_width = 0;
            for (std::int32_t index = 0; index < count; ++index) {
                auto item = menu->items[static_cast<std::size_t>(index)];
                if (item->separator) {
                    item->set_shortcut_text("");
                } else {
                    item->as_gui_object()->format_shortcut_keys(&shortcut);
                    item->set_shortcut_text(shortcut.c_str());
                }
                std::int32_t item_width = 0;
                std::int32_t item_height = 0;
                if (!item->hidden) {
                    if (item->separator) {
                        item_height = separator_height;
                    } else {
                        auto const& name = item->text.wide;
                        auto const name_extent = font->text_width(name.data(), name.size());
                        auto const& shortcut_name = item->shortcut_text.wide;
                        if (!shortcut_name.empty()) {
                            auto const extent = font->text_width(shortcut_name.data(), shortcut_name.size());
                            auto const value = static_cast<std::int32_t>(extent + static_cast<float>(shortcut_offset));
                            shortcut_width = shortcut_width > value ? shortcut_width : value;
                        }
                        auto const line_height = font->height();
                        item_width = item_insets.left + static_cast<std::int32_t>(name_extent) + item_insets.right;
                        item_height = item_insets.top + static_cast<std::int32_t>(line_height) + item_insets.bottom;
                    }
                }
                item->rect.x = left;
                item->rect.y = top;
                item->rect.width = 0;
                item->rect.height = item_height;
                name_width = item_width > name_width ? item_width : name_width;
                top += item_height;
            }
            content_width = name_width + shortcut_width;
            for (std::int32_t index = 0; index < count; ++index) {
                menu->items[static_cast<std::size_t>(index)]->rect.width = content_width;
            }
        }
    }
    set_preferred_size(left + content_width + border_insets.right, border_insets.bottom + top);
    invalidate_area(nullptr);
}

void MenuView::set_item_insets(Insets const* insets) {
    item_insets = *insets;
    update_layout();
}

Rect MenuView::visible_screen_rect() const {
    if (menu != nullptr) {
        std::int32_t found = -1;
        auto const count = static_cast<std::int32_t>(menu->items.size());
        for (std::int32_t index = 0; index < count; ++index) {
            auto const* item = menu->items[static_cast<std::size_t>(index)].get();
            if (item->selected && !item->hidden) {
                found = index;
                break;
            }
        }
        if (found >= 0 && found < static_cast<std::int32_t>(menu->items.size())) {
            if (window == nullptr) {
                return {};
            }
            auto const* item = menu->items[static_cast<std::size_t>(found)].get();
            auto const origin = Point{.x = item->rect.x, .y = item->rect.y};
            Point screen;
            window->view_to_screen(this, &origin, &screen);
            return {.x = screen.x, .y = screen.y, .width = item->rect.width, .height = item->rect.height};
        }
    }
    return View::visible_screen_rect();
}

void MenuView::item_screen_rect(std::int32_t index, Rect* result) const {
    *result = {};
    if (index < 0 || menu == nullptr || static_cast<std::int32_t>(menu->items.size()) <= index || window == nullptr) {
        return;
    }
    *result = menu->items[static_cast<std::size_t>(index)]->rect;
    auto const origin = Point{.x = result->x, .y = result->y};
    Point screen;
    window->view_to_screen(this, &origin, &screen);
    result->x = screen.x;
    result->y = screen.y;
}

std::int32_t MenuView::item_index_at(Point const* point) const {
    if (menu == nullptr) {
        return -1;
    }
    auto const y = point->y;
    if (y < 0) {
        return -1;
    }
    auto const count = static_cast<std::int32_t>(menu->items.size());
    std::int32_t top = 0;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const bottom = menu->items[static_cast<std::size_t>(index)]->rect.height + top;
        if (y >= top && y < bottom) {
            return index;
        }
        top = bottom;
    }
    return -1;
}

void MenuView::set_highlighted(std::int32_t index) {
    if (menu == nullptr) {
        return;
    }
    auto const count = static_cast<std::int32_t>(menu->items.size());
    auto changed = false;
    for (std::int32_t position = 0; position < count; ++position) {
        auto* const item = menu->items[static_cast<std::size_t>(position)].get();
        auto const wanted = static_cast<std::uint32_t>(position) == static_cast<std::uint32_t>(index);
        if (wanted != item->selected) {
            item->selected = wanted;
            changed = true;
        }
    }
    if (!changed) {
        return;
    }
    fire_menu_event(ViewEvent::menu_item_highlighted, index);
    invalidate_area(nullptr);
    set_focused(true);
}

void MenuView::set_highlighted_selectable(std::int32_t index) {
    if (menu == nullptr) {
        return;
    }
    std::int32_t selected;
    if (index >= -1 && index < static_cast<std::int32_t>(menu->items.size())) {
        selected = menu->selected_index();
        if (index != -1 && !menu->items[static_cast<std::size_t>(index)]->is_selectable()) {
            index = -1;
        }
    } else {
        selected = menu->selected_index();
        index = -1;
    }
    if (index != selected) {
        set_highlighted(index);
    }
}

void MenuView::clear_highlight() {
    highlighted_index = -1;
    if (menu != nullptr && menu->selected_index() != -1) {
        set_highlighted(-1);
    }
    invalidate_area(nullptr);
}

void MenuView::activate_item(std::int32_t index, bool select_first, bool by_controller) {
    set_highlighted(index);
    Variant const first = (select_first ? MENU_ACTIVATION_SELECT_FIRST : 0) | (by_controller ? MENU_ACTIVATION_BY_CONTROLLER : 0);
    fire_event(ViewEvent::menu_item_activated, index, first, Variant{});
}

void MenuView::cancel_menu() {
    set_highlighted(-1);
    fire_menu_event(ViewEvent::menu_cancelled, 0);
}

void MenuView::select_next_item() {
    if (menu == nullptr) {
        return;
    }
    auto const count = static_cast<std::int32_t>(menu->items.size());
    auto const start = menu->selected_index() + 1;
    for (auto position = start; position < count; ++position) {
        if (menu->items[static_cast<std::size_t>(position)]->is_selectable()) {
            set_highlighted(position);
            return;
        }
    }
    for (std::int32_t position = 0; position < count; ++position) {
        if (menu->items[static_cast<std::size_t>(position)]->is_selectable()) {
            set_highlighted(position);
            return;
        }
    }
}

bool MenuView::mouse_moved(Point const* point) {
    if (point->x < 0 || point->y >= rect.height || point->y < 0 || point->x >= rect.width) {
        return true;
    }
    auto const index = item_index_at(point);
    if (index != -1 && menu != nullptr && menu->items[static_cast<std::size_t>(index)]->is_selectable()) {
        set_highlighted(index);
    }
    if (index == highlighted_index) {
        return true;
    }
    highlighted_index = index;
    fire_menu_event(ViewEvent::menu_item_hovered, index);
    return true;
}

bool MenuView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const*) {
    if (!has_focus()) {
        set_focused(true);
    }
    if (button != MouseButton::left || !down) {
        return true;
    }
    auto const index = item_index_at(point);
    if (index == -1 || menu == nullptr) {
        return true;
    }
    if (!menu->items[static_cast<std::size_t>(index)]->is_selectable()) {
        return true;
    }
    activate_item(index, false, false);
    return true;
}

bool MenuView::key_down(KeyCode key, std::int32_t, KeyAction action) {
    if (!has_focus()) {
        return false;
    }
    switch (key) {
    case KeyCode::up:
        if (action != KeyAction::released) {
            select_previous_item();
        }
        return true;
    case KeyCode::down:
        if (action != KeyAction::released) {
            select_next_item();
        }
        return true;
    case KeyCode::left:
        if (action == KeyAction::pressed) {
            fire_menu_event(ViewEvent::menu_left, 0);
        }
        return true;
    case KeyCode::right: {
        if (action != KeyAction::pressed) {
            return true;
        }
        auto const selected = menu->selected_index();
        if (selected != -1) {
            auto* const item = menu->items[static_cast<std::size_t>(selected)].get();
            if (item->is_enabled() && item->as_menu_item_menu() != nullptr) {
                activate_item(selected, true, false);
                return true;
            }
        }
        fire_menu_event(ViewEvent::menu_right, 0);
        return true;
    }
    case KeyCode::enter:
    case KeyCode::return_key:
        if (action == KeyAction::pressed) {
            activate_item(menu->selected_index(), false, false);
        }
        return true;
    case KeyCode::escape:
        if (action == KeyAction::pressed) {
            cancel_menu();
        }
        return true;
    default:
        return false;
    }
}

bool MenuView::character_typed(std::uint32_t character) {
    auto const focused = has_focus();
    if (character != 9 || !focused) {
        return false;
    }
    if (menu == nullptr) {
        return false;
    }
    auto const count = static_cast<std::int32_t>(menu->items.size());
    std::int32_t visible_selected = -1;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const* item = menu->items[static_cast<std::size_t>(index)].get();
        if (item->selected && !item->hidden) {
            visible_selected = index;
            break;
        }
    }
    if (visible_selected == -1) {
        return false;
    }
    if (is_key_pressed(KeyCode::shift)) {
        select_previous_item();
    } else {
        select_next_item();
    }
    return true;
}

bool MenuView::navigate(NavigationEvent const* event) {
    switch (event->command) {
    case NavigationCommand::select:
        if (!has_focus()) {
            return false;
        }
        if (event->pressed == NavigationPressState::pressed) {
            activate_item(menu->selected_index(), true, true);
        }
        return true;
    case NavigationCommand::cancel:
        if (!has_focus()) {
            return false;
        }
        if (event->pressed == NavigationPressState::pressed) {
            cancel_menu();
        }
        return true;
    case NavigationCommand::up:
        if (event->pressed != NavigationPressState::pressed || !has_focus()) {
            return false;
        }
        select_previous_item();
        warp_pointer_to_focus_view();
        return true;
    case NavigationCommand::down:
        if (event->pressed != NavigationPressState::pressed || !has_focus()) {
            return false;
        }
        select_next_item();
        warp_pointer_to_focus_view();
        return true;
    case NavigationCommand::left:
    case NavigationCommand::right:
        if (event->pressed != NavigationPressState::pressed || !has_focus()) {
            return false;
        }
        fire_menu_event(event->command == NavigationCommand::left ? ViewEvent::menu_left : ViewEvent::menu_right, 0);
        return true;
    case NavigationCommand::stick_step: {
        if (event->pressed == NavigationPressState::released || !has_focus()) {
            return false;
        }
        auto const angle = event->angle;
        if (angle >= -engine::radians(45.0f) && angle < engine::radians(45.0f)) {
            select_previous_item();
            warp_pointer_to_focus_view();
            return true;
        }
        if (angle < -engine::radians(135.0f) || angle >= engine::radians(135.0f)) {
            select_next_item();
            warp_pointer_to_focus_view();
            return true;
        }
        if (angle < -engine::radians(45.0f) && submenu) {
            cancel_menu();
        }
        return true;
    }
    default:
        return false;
    }
}

void MenuView::paint(Graphics* graphics) {
    draw_skin(graphics, nullptr);
    auto const horizontal_padding = scaled(4);
    auto const vertical_padding = scaled(2);
    if (menu == nullptr) {
        return;
    }
    auto* const current_skin = skin();
    auto const count = static_cast<std::int32_t>(menu->items.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto item = menu->items[static_cast<std::size_t>(index)];
        auto* const entry = item.get();
        entry->item_type = MenuItemType::normal;
        entry->paint(graphics);
        if (entry->hidden) {
            continue;
        }
        if (entry->separator) {
            entry->item_type = MenuItemType::separator;
            entry->paint(graphics);
            continue;
        }
        auto const enabled = entry->is_enabled();
        auto const* const icon = entry->icons.icon(enabled);
        auto const checked = entry->checked;
        if (checked && icon == nullptr) {
            entry->item_type = MenuItemType::check;
            entry->paint(graphics);
        } else if (icon != nullptr) {
            if (checked) {
                entry->paint_highlight(graphics, scaled(1));
            }
            auto const previous_mode = graphics->set_blend_mode(BlendMode::alpha_blend);
            graphics->draw_bitmap(entry->rect.x + horizontal_padding, entry->rect.y + vertical_padding, icon);
            graphics->set_blend_mode(previous_mode);
        }
        if (font != nullptr) {
            graphics->set_font(font.get());
            paint_item_text(graphics, entry, icon != nullptr);
        }
        if (entry->as_menu_item_menu() != nullptr) {
            entry->paint_submenu_arrow(graphics, current_skin);
        }
    }
}

}
