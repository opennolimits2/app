#include "engine/gui/gui_pop_up_menu.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_menu_view.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/pop_up_menu.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/localization.hpp"
#include "engine/wide_text.hpp"

#include <cstdint>
#include <cstring>
#include <ranges>
#include <string>

namespace engine::gui {
MenuItem::MenuItem() {
    if (auto* current = skin(); current != nullptr) {
        apply_skin(current);
    }
}

MenuItem::~MenuItem() = default;

MenuItemMenu* MenuItem::as_menu_item_menu() {
    return nullptr;
}

char const* MenuItem::skin_class_name() const {
    auto const* other_name = item_type == MenuItemType::separator ? "menuItemSeparator" : "menuItemBackground";
    return item_type == MenuItemType::check ? "menuItemCheck" : other_name;
}

void MenuItem::set_disabled_message(char const* message) {
    disabled_message.assign(message);
}

void MenuItem::set_shortcut_text(char const* new_text) {
    shortcut_text.assign(new_text);
}

bool MenuItem::string_property(char const* name, std::string* result) {
    auto const matches = std::strcmp(name, "stringvalue") == 0;
    if (matches) {
        *result = text.narrow;
    }
    return matches;
}

bool MenuItem::press_if_enabled() {
    if (enabled == 0) {
        return false;
    }
    auto* const object = as_gui_object();
    if (object->event_callback == nullptr) {
        if (owner_menu == nullptr) {
            return false;
        }
        auto* top = owner_menu;
        while (top->owner_menu != nullptr) {
            top = top->owner_menu;
        }
        auto* const callback = top->event_callback.get();
        if (callback == nullptr) {
            return false;
        }
        object->event_callback = IntrusivePointer<RefObject>::retained(callback);
    }
    if (owner_menu != nullptr && owner_menu->pop_up != nullptr) {
        auto* const pop_up = owner_menu->pop_up;
        if (auto* const child = pop_up->child.get(); child != nullptr) {
            pop_up->submenu_close_pending = 0;
            pop_up->hover_submenu_index = -1;
            if (pop_up->open_submenu_index != -1) {
                pop_up->requested_submenu_index = -1;
                child->finish(-1, false);
            }
        }
        pop_up->selected_index = -1;
        pop_up->dismissed = true;
        for (auto const& entry : pop_up->menu->items) {
            entry->selected = false;
        }
        pop_up->window->hide();
    }
    send_object_event(object, static_cast<std::int32_t>(ViewEvent::pressed), 0, Variant{}, Variant{});
    return true;
}

bool MenuItem::set_text(char const* new_text) {
    return text.assign(new_text);
}

void MenuItem::set_text_from_string(std::string const* new_text) {
    if (text.narrow == *new_text) {
        return;
    }
    text.narrow = *new_text;
    assign_wide_from_utf8(text.wide, text.narrow.c_str());
}

void MenuItem::set_text_and_identifier(char const* default_text, char const* identifier) {
    auto const* const translated = localized_text_by_name(identifier);
    if (translated == nullptr) {
        text.assign(default_text);
    } else if (text.narrow != *translated) {
        text.narrow = *translated;
        assign_wide_from_utf8(text.wide, text.narrow.c_str());
    }
    as_gui_object()->identifier.assign(identifier);
}

bool MenuItem::is_selectable() const {
    return !separator && !hidden;
}

void MenuItem::paint_highlight(Graphics* graphics, std::int32_t unit) {
    auto area = rect;
    area.y += unit;
    area.width -= unit;
    area.height -= 2 * unit;
    auto const is_selected = selected != 0;
    auto const previous_mode = graphics->set_blend_mode(is_selected ? BlendMode::alpha_blend : BlendMode::copy);
    auto const base = is_selected ? 0x3c000000u : 0xff000000;
    auto const previous_gradient = graphics->gradient_enabled;
    graphics->gradient_enabled = true;
    graphics->set_gradient_rect(&area);
    graphics->set_gradient_color(0, base | 0xaaaaaa);
    graphics->set_gradient_color(1, base | 0xaaaaaa);
    graphics->set_gradient_color(2, base | 0x505050);
    graphics->set_gradient_color(3, base | 0x505050);
    graphics->fill_rounded_rect(&area, area.height / 2);
    graphics->set_blend_mode(previous_mode);
    graphics->gradient_enabled = previous_gradient;
}

void MenuItem::paint_submenu_arrow(Graphics* graphics, Skin* current_skin) {
    auto const is_enabled = enabled != 0;
    auto const is_selected = selected != 0;
    auto const* name = !is_enabled ? "subMenuArrowRightGrayBitmap" : is_selected ? "subMenuArrowRightWhiteBitmap" : "subMenuArrowRightBitmap";
    auto const plain = !is_enabled || is_selected;
    auto const* const arrow = static_cast<Bitmap const*>(current_skin->find_bitmap(name));
    if (arrow == nullptr) {
        return;
    }
    auto const arrow_inset = scaled(0xb);
    auto const arrow_top = scaled(5);
    BlendMode previous_mode;
    if (plain || !is_dark_skin()) {
        previous_mode = graphics->set_blend_mode(BlendMode::alpha_blend);
    } else {
        std::uint32_t color = 0xffffffff;
        current_skin->find_color("textColor", &color);
        previous_mode = graphics->set_blend_mode(BlendMode::inverted_modulate_alpha_blend);
        graphics->set_color(color);
    }
    graphics->draw_bitmap(rect.width + rect.x - arrow_inset, arrow_top + rect.y, arrow);
    graphics->set_blend_mode(previous_mode);
}

bool MenuItem::has_submenu_items() {
    auto* const submenu = as_menu_item_menu();
    return submenu != nullptr && static_cast<std::int32_t>(submenu->items.size()) > 0;
}
}
