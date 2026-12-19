#include "engine/gui/menu_bar_view.hpp"

#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_object_iterator_callback.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/pop_up_menu.hpp"
#include "engine/scalar_math.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <ranges>
#include <span>
#include <string>
#include <utility>

namespace engine::gui {
char const* MenuBarView::MenuBarMenu::skin_class_name() const {
    return "menubarMenu";
}

namespace {
constexpr std::int32_t NO_MENU = -1;
}

bool MenuBarView::accepts_focus() {
    return is_enabled();
}

void MenuBarView::focus_gained(FocusReason) {
    if (open_index != NO_MENU) {
        return;
    }
    if (menus.empty()) {
        highlighted_index = NO_MENU;
        return;
    }
    highlighted_index = 0;
    invalidate_area(nullptr);
}

void MenuBarView::focus_lost(FocusReason) {
    if (open_index != NO_MENU || highlighted_index == NO_MENU) {
        return;
    }
    highlighted_index = NO_MENU;
    invalidate_area(nullptr);
}

void MenuBarView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    style->find_insets("itemInsets", &item_insets, true);
}

bool MenuBarView::character_typed(std::uint32_t) {
    return false;
}

namespace {
constexpr std::int32_t NO_INDEX = -1;

using MenuBarMenu = MenuBarView::MenuBarMenu;

bool is_pressed_once(NavigationEvent const* event) {
    return event->pressed == NavigationPressState::pressed;
}
}

MenuBarMenu::MenuBarMenu(MenuItemMenu* shown_menu) {
    menu = IntrusivePointer<MenuItemMenu>::retained(shown_menu);
    apply_current_skin();
}

MenuBarMenu::~MenuBarMenu() = default;

void MenuBarMenu::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    GUIRectElementObject::apply_skin_style(skin, skin_class, style);
    auto found = style->find_font("font");
    font = std::move(found);
    style->find_insets("itemInsets", &item_insets, true);
    preferred_width = item_insets.right + item_insets.left;
    preferred_height = item_insets.bottom + item_insets.top;
    if (font == nullptr) {
        return;
    }
    auto const& wide = menu->text.wide;
    auto const text_width = std::ceil(font->text_width(wide.data(), wide.size()));
    preferred_width = static_cast<std::int32_t>(text_width + static_cast<float>(preferred_width));
    auto const text_height = std::ceil(font->height());
    preferred_height = static_cast<std::int32_t>(text_height + static_cast<float>(preferred_height));
}

bool MenuBarMenu::string_property(char const* name, std::string* result) {
    if (std::strcmp(name, "title") != 0) {
        return GUIObject::string_property(name, result);
    }
    *result = menu->text.narrow;
    return true;
}

MenuBarView::MenuBarView() {
    flags &= ~static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
}

MenuBarView::~MenuBarView() = default;

void MenuBarView::add_menu(MenuItemMenu* menu) {
    if (menu == nullptr) {
        return;
    }
    auto* menu_object = menu->as_gui_object();
    if (menu_object->event_callback == nullptr && event_callback != nullptr) {
        menu_object->set_event_callback_object(event_callback.get());
    }
    IntrusivePointer<MenuBarMenu> created{new MenuBarMenu(menu)};
    menus.push_back(created);
    add_element(created.get());
    layout();
    invalidate_area(nullptr);
}

void MenuBarView::layout() {
    std::int32_t left = item_insets.left;
    for (auto const& menu : menus) {
        menu->rect.x = left;
        menu->rect.y = item_insets.top;
        menu->rect.width = menu->preferred_width;
        menu->rect.height = rect.height - (item_insets.top + item_insets.bottom);
        left = left + menu->preferred_width;
    }
    std::int32_t preferred_width = 0;
    float vertical_extent = 0.0f;
    if (!menus.empty()) {
        std::int32_t tallest = 0;
        for (auto const& menu : menus) {
            tallest =tallest > menu->preferred_height ? tallest : menu->preferred_height;
        }
        auto const& last = menus.back()->rect;
        preferred_width = last.width + last.x + item_insets.right;
        vertical_extent = static_cast<float>(item_insets.top + tallest + item_insets.bottom);
    }
    auto const minimum_height = std::ceil(scale() * 9.0f);
    set_preferred_size(preferred_width, static_cast<std::int32_t>(vertical_extent + minimum_height));
}

void MenuBarView::broadcast_extra_views(GUIObjectIteratorCallback* callback) {
    if (menus.empty()) {
        return;
    }
    for (std::size_t index = 0; index < menus.size() && callback->continues; ++index) {
        auto* menu = menus[index]->menu.get();
        for (std::size_t item_index = 0; item_index < menu->items.size(); ++item_index) {
            auto const item = menu->items[item_index];
            if (item != nullptr) {
                callback->visit(item->as_gui_object());
                if (!callback->continues) {
                    break;
                }
            }
        }
    }
}

void MenuBarView::paint(Graphics* graphics) {
    draw_skin(graphics, nullptr);
    std::int32_t index = 0;
    for (auto const& menu : menus) {
        auto& element = *menu;
        element.pressed = index == highlighted_index ? 1 : 0;
        element.paint(graphics);
        element.pressed = 0;
        ++index;
    }
}

Rect MenuBarView::visible_screen_rect() const {
    if (menus.empty()) {
        return View::visible_screen_rect();
    }
    Rect united = menus.front()->rect;
    for (auto const& menu : std::span{menus}.subspan(1)) {
        united = united.united(menu->rect);
    }
    Point const origin = {.x = united.x, .y = united.y};
    Point screen_origin;
    view_to_screen(&origin, &screen_origin);
    return {.x = screen_origin.x, .y = screen_origin.y, .width = united.width, .height = united.height};
}

Point MenuBarView::visible_screen_end() const {
    if (highlighted_index < 0 || static_cast<std::size_t>(highlighted_index) >= menus.size()) {
        return View::visible_screen_end();
    }
    auto const& rect = menus[highlighted_index]->rect;
    Point const origin = {.x = rect.x, .y = rect.y};
    Point screen_origin;
    view_to_screen(&origin, &screen_origin);
    return {.x = screen_origin.x + rect.width, .y = screen_origin.y + rect.height};
}

std::int32_t MenuBarView::menu_index_at(Point const* point) const {
    for (std::size_t index = 0; index < menus.size(); ++index) {
        if (menus[index]->rect.contains(*point)) {
            return static_cast<std::int32_t>(index);
        }
    }
    return NO_INDEX;
}

bool MenuBarView::navigate(NavigationEvent const* event) {
    if (!is_enabled()) {
        return false;
    }
    if (open_index != NO_INDEX) {
        return false;
    }
    if (menus.empty()) {
        return false;
    }
    if (!has_focus()) {
        return false;
    }
    auto const count = static_cast<std::int32_t>(menus.size());
    auto const apply_highlight = [&](std::int32_t index) {
        highlighted_index = index;
        invalidate_area(nullptr);
        warp_pointer_to_focus_view();
        return true;
    };
    switch (event->command) {
    case NavigationCommand::select:
        if (is_pressed_once(event) && highlighted_index != NO_INDEX) {
            open_menu(highlighted_index, NO_INDEX);
        }
        return true;
    case NavigationCommand::next:
        if (!is_pressed_once(event)) {
            return true;
        }
        return apply_highlight((highlighted_index > 0 ? highlighted_index : count) - 1);
    case NavigationCommand::previous: {
        if (!is_pressed_once(event)) {
            return true;
        }
        auto const following = static_cast<std::int64_t>(highlighted_index) + 1;
        return apply_highlight(following == count ? 0 : static_cast<std::int32_t>(following));
    }
    case NavigationCommand::stick_step: {
        auto const angle = event->angle;
        if (angle > engine::radians(-135.0f) && angle < engine::radians(-45.0f)) {
            auto const previous_index = highlighted_index - 1;
            if (previous_index < 0) {
                return !is_pressed_once(event);
            }
            if (!is_pressed_once(event)) {
                return true;
            }
            return apply_highlight(previous_index);
        }
        if (!(angle > engine::radians(45.0f)) || !(angle < engine::radians(135.0f))) {
            return false;
        }
        auto const following = static_cast<std::int64_t>(highlighted_index) + 1;
        if (following == count) {
            return !is_pressed_once(event);
        }
        if (!is_pressed_once(event)) {
            return true;
        }
        return apply_highlight(static_cast<std::int32_t>(following));
    }
    default:
        return false;
    }
}

void MenuBarView::open_menu(std::int32_t menu_index, std::int32_t item_index) {
    auto const restore_after_menu = [this] {
        if (event_callback != nullptr && window != nullptr && focus_target != nullptr) {
            auto const target = std::move(focus_target);
            auto* target_object = target.get();
            if (target_object->event_callback == nullptr) {
                target_object->set_event_callback(event_callback_reference());
            }
            Variant first;
            Variant second;
            send_object_event(target_object, 0, 0, first, second);
            return;
        }
        auto const disabled_reference = std::move(disabled_item);
        auto* disabled = disabled_reference.get();
        if (disabled == nullptr) {
            return;
        }
        std::string const message = disabled->disabled_message.narrow;
        if (!message.empty()) {
            std::string const title = disabled->text.narrow;
            auto const buttons = MessageDialogFlag::ok | MessageDialogFlag::info_icon;
            MessageDialog::show_modal(title.c_str(), message.c_str(), &buttons);
        }
    };
    if (open_index != menu_index) {
        Variant first;
        Variant second;
        fire_event(ViewEvent::menu_bar_item_selected, menu_index, first, second);
        auto const previously_open = open_index;
        pending_open_index = menu_index;
        if (previously_open == NO_INDEX) {
            auto next_index = menu_index;
            while (next_index != NO_INDEX && static_cast<std::size_t>(next_index) < menus.size()) {
                auto* bar_menu = menus[next_index].get();
                auto const& rect = bar_menu->rect;
                Point const origin = {.x = rect.x, .y = rect.y + rect.height - 2};
                Point screen_position;
                window->view_to_screen(this, &origin, &screen_position);
                open_index = pending_open_index;
                pending_open_index = NO_INDEX;
                auto* shown_menu = bar_menu->menu.get();
                auto const item_count = static_cast<std::int32_t>(shown_menu->items.size());
                if (item_count == 0) {
                    open_index = NO_INDEX;
                    break;
                }
                auto selected = item_index;
                if (selected != NO_INDEX) {
                    auto const clamped = selected < item_count - 1 ? selected : item_count - 1;
                    selected = selected > 0 ? clamped : 0;
                }
                shown_menu->set_default_item(static_cast<std::uint32_t>(selected));
                {
                    auto const created = std::make_unique<PopUpMenu>(shown_menu, this, PopUpMenuOptions{.activates_disabled_items = true, .wide = true});
                    pop_up = created.get();
                    created->show(1, &screen_position);
                    pop_up = nullptr;
                }
                next_index = pending_open_index;
                open_index = NO_INDEX;
            }
            highlighted_index = NO_INDEX;
            invalidate_area(nullptr);
            if (pop_up == nullptr) {
                restore_after_menu();
            }
            return;
        }
        if (pop_up != nullptr) {
            pop_up->finish(NO_INDEX, false);
        }
    }
    if (pop_up != nullptr) {
        return;
    }
    restore_after_menu();
}

bool MenuBarView::mouse_moved(Point const* point) {
    auto const hovered_index = menu_index_at(point);
    if (!menus.size()) {
        if (open_index == NO_INDEX) {
            open_menu(NO_INDEX, NO_INDEX);
        }
        return true;
    }
    if (open_index != NO_INDEX && hovered_index == NO_INDEX) {
        return true;
    }
    auto selected = NO_INDEX;
    for (std::size_t index = 0; index < menus.size(); ++index) {
        auto& element = *menus[index];
        auto const was_hovered = element.hovered;
        auto repaint = false;
        if (hovered_index != static_cast<std::int32_t>(index)) {
            if (was_hovered) {
                element.hovered = false;
                repaint = element.repaints_on_hover;
            }
            if (static_cast<std::uint32_t>(highlighted_index) == index) {
                highlighted_index = NO_INDEX;
                invalidate_area(&element.rect);
            } else if (repaint) {
                invalidate_area(&element.rect);
            }
            continue;
        }
        if (!was_hovered) {
            element.hovered = true;
            repaint = element.repaints_on_hover;
        }
        if (open_index == NO_INDEX) {
            if (repaint) {
                invalidate_area(&element.rect);
            }
            continue;
        }
        selected = hovered_index;
        if (highlighted_index == NO_INDEX) {
            highlighted_index = hovered_index;
            invalidate_area(&element.rect);
        } else if (repaint) {
            invalidate_area(&element.rect);
        }
    }
    open_menu(selected, NO_INDEX);
    return true;
}

bool MenuBarView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const*) {
    auto target = open_index;
    if (button == MouseButton::left && down) {
        auto hovered = menu_index_at(point);
        target = NO_INDEX;
        if (hovered != NO_INDEX) {
            if (open_index == NO_INDEX) {
                target = hovered;
                if (highlighted_index == NO_INDEX) {
                    highlighted_index = hovered;
                    invalidate_area(nullptr);
                }
            } else if (highlighted_index == hovered) {
                highlighted_index = NO_INDEX;
                invalidate_area(nullptr);
            }
        } else if (highlighted_index != NO_INDEX) {
            highlighted_index = NO_INDEX;
            invalidate_area(nullptr);
        }
    }
    open_menu(target, NO_INDEX);
    return true;
}

bool MenuBarView::key_down(KeyCode key, std::int32_t, KeyAction action) {
    if (open_index != NO_INDEX) {
        return false;
    }
    if (menus.empty()) {
        return false;
    }
    auto const count = static_cast<std::int32_t>(menus.size());
    if (key == KeyCode::right) {
        if (action == KeyAction::released) {
            return true;
        }
        auto const following = highlighted_index + 1;
        highlighted_index = following >= count ? 0 : highlighted_index + 1;
        invalidate_area(nullptr);
        return true;
    }
    if (key == KeyCode::left) {
        if (action == KeyAction::released) {
            return true;
        }
        highlighted_index = (highlighted_index < 1 ? count : highlighted_index) - 1;
        invalidate_area(nullptr);
        return true;
    }
    if (key != KeyCode::enter && key != KeyCode::return_key && key != KeyCode::down) {
        return false;
    }
    if (action == KeyAction::pressed && highlighted_index >= 0 && static_cast<std::size_t>(highlighted_index) < menus.size()) {
        open_menu(highlighted_index, 0);
    }
    return true;
}

IntrusivePointer<MenuItem> MenuBarView::find_menu_item(char const* identifier) {
    IntrusivePointer<MenuItem> result;
    for (auto const& menu : menus) {
        result = menu->menu->find_item(identifier);
        if (result.get() != nullptr) {
            break;
        }
    }
    return result;
}

void MenuBarView::remember_activated_item(MenuItem* item) {
    if (item->enabled) {
        if (item->identifier.empty()) {
            return;
        }
        if (focus_target.get() == item) {
            return;
        }
        focus_target = IntrusivePointer<GUIObject>::retained(item);
        return;
    }
    if (item->disabled_message.narrow.empty()) {
        return;
    }
    if (disabled_item.get() == item) {
        return;
    }
    disabled_item = IntrusivePointer<MenuItem>::retained(item);
}

void MenuBarView::open_previous_menu() {
    if (menus.empty() || highlighted_index == NO_INDEX || open_index == NO_INDEX || pop_up == nullptr) {
        return;
    }
    auto const count = static_cast<std::int32_t>(menus.size());
    auto const previous_index = (highlighted_index < 1 ? count : highlighted_index) - 1;
    pop_up->finish(NO_INDEX, true);
    highlighted_index = previous_index;
    invalidate_area(nullptr);
    open_menu(previous_index, NO_INDEX);
}

void MenuBarView::open_next_menu() {
    if (menus.empty() || highlighted_index == NO_INDEX || open_index == NO_INDEX || pop_up == nullptr) {
        return;
    }
    auto const following = static_cast<std::int64_t>(highlighted_index) + 1;
    auto const next_index = following < static_cast<std::int64_t>(menus.size()) ? static_cast<std::int32_t>(following) : 0;
    pop_up->finish(NO_INDEX, true);
    highlighted_index = next_index;
    invalidate_area(nullptr);
    open_menu(next_index, NO_INDEX);
}

char const* MenuBarView::skin_class_name() const {
    return "menubarView";
}

MenuBarView* MenuBarView::as_menu_bar_view() {
    return this;
}
}
