#include "engine/gui/tab_view.hpp"

#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/scalar_math.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace engine::gui {
char const* TabView::TabElement::skin_class_name() const {
    return "tab";
}

std::int32_t TabView::valid_tab_selection() {
    auto const selected = integer_value();
    if (selected < -1) {
        return -1;
    }
    auto const count = tab_count();
    return selected < count ? selected : -1;
}

namespace {
bool tab_contains(TabView::TabElement const& tab, Point const& point) {
    auto const& area = tab.rect;
    return area.x <= point.x && area.y <= point.y && area.width + area.x > point.x && area.height + area.y > point.y;
}
}

TabView::TabView() {
    value = -1.0;
    set_enabled_when_active(true);
    flags |= static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
}

TabView::~TabView() = default;

void TabView::repaint() {
    invalidate_area(nullptr);
}

void TabView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    style->find_integer("minTabWidth", &minimum_tab_width, true);
    style->find_integer("tabOffsetX", &tab_offset_x, true);
    style->find_integer("tabHeight", &tab_height, true);
    skin_font = style->find_font("font");
    if (font != skin_font) {
        font = skin_font;
        invalidate_area(nullptr);
    }
    for (auto const& tab : tabs) {
        tab->as_gui_object()->set_skin_style_name(skin_style_name);
    }
}

void TabView::set_font_name(char const* name) {
    if (name != nullptr) {
        font_name.assign(name);
    }
    if (!font_name.empty()) {
        auto found = engine::gui::skin_font(skin(), font_name.c_str(), false, 0);
        if (found.get() == nullptr) {
            if (font != skin_font) {
                font = skin_font;
                invalidate_area(nullptr);
            }
            return;
        }
        if (font != found) {
            font = found;
            invalidate_area(nullptr);
        }
        return;
    }
    if (font != skin_font) {
        font = skin_font;
        invalidate_area(nullptr);
    }
}

bool TabView::accepts_focus() {
    if (!is_enabled()) {
        return false;
    }
    return !tabs.empty();
}

Rect TabView::visible_screen_rect() const {
    if (tabs.empty()) {
        return View::visible_screen_rect();
    }
    auto bounds = tabs[0]->rect;
    for (std::size_t index = 1; index != tabs.size(); ++index) {
        bounds = bounds.united(tabs[index]->rect);
    }
    Point const origin{.x = bounds.x, .y = bounds.y};
    Point screen;
    view_to_screen(&origin, &screen);
    bounds.x = screen.x;
    bounds.y = screen.y;
    return bounds;
}

Point TabView::visible_screen_end() const {
    auto const index = integer_value();
    auto const child_count = static_cast<std::int32_t>(child_views.size());
    if (index >= 0 && index < child_count && static_cast<std::size_t>(index) < tabs.size()) {
        auto const& tab = *tabs[index];
        Point const origin{.x = tab.rect.x, .y = tab.rect.y};
        Point screen;
        view_to_screen(&origin, &screen);
        return {.x = screen.x + tab.rect.width, .y = screen.y + tab.rect.height};
    }
    return View::visible_screen_end();
}

void TabView::select_tab(std::int32_t index) {
    this->set_integer_value(index);
}

void TabView::select_previous_tab() {
    auto const current = integer_value();
    auto const child_count = static_cast<std::int32_t>(child_views.size());
    auto const target = current >= 1 && current < child_count ? current - 1 : child_count - 1;
    this->set_integer_value(target);
    set_focused(true);
}

void TabView::select_next_tab() {
    auto const current = integer_value();
    auto const child_count = static_cast<std::int32_t>(child_views.size());
    auto next = std::int32_t{0};
    if (current >= -1) {
        next = current >= child_count ? 0 : current + 1;
    }
    auto const target = next < static_cast<std::int32_t>(tabs.size()) ? next : 0;
    this->set_integer_value(target);
    set_focused(true);
}

bool TabView::key_down(KeyCode key, std::int32_t, KeyAction action) {
    if (!has_focus() || !is_enabled() || tabs.empty()) {
        return false;
    }
    if (key == KeyCode::right) {
        if (action == KeyAction::released) {
            return true;
        }
        select_next_tab();
        return true;
    }
    if (key != KeyCode::left) {
        return false;
    }
    if (action == KeyAction::released) {
        return true;
    }
    select_previous_tab();
    return true;
}

bool TabView::navigate(NavigationEvent const* event) {
    if (!is_enabled() || tabs.empty()) {
        return false;
    }
    switch (event->command) {
    case NavigationCommand::next:
        if (event->pressed == NavigationPressState::released) {
            return true;
        }
        select_previous_tab();
        warp_pointer_to_focus_view();
        return true;
    case NavigationCommand::previous:
        if (event->pressed == NavigationPressState::released) {
            return true;
        }
        select_next_tab();
        warp_pointer_to_focus_view();
        return true;
    case NavigationCommand::stick_step: {
        if (!has_focus() || event->pressed == NavigationPressState::released) {
            return false;
        }
        auto const angle = event->angle;
        if (angle > radians(-135.0f) && angle < radians(-45.0f)) {
            auto const current = integer_value();
            if (current == 0 && child_views.size() > 0) {
                return event->pressed != NavigationPressState::pressed;
            }
            if (event->pressed != NavigationPressState::pressed) {
                return true;
            }
            select_previous_tab();
            warp_pointer_to_focus_view();
            return true;
        }
        if (!(angle > radians(45.0f) && angle < radians(135.0f))) {
            return false;
        }
        auto const current = integer_value();
        auto const child_count = static_cast<std::int32_t>(child_views.size());
        auto next = std::int32_t{0};
        if (current >= -1) {
            next = current >= child_count ? 0 : current + 1;
        }
        if (next == static_cast<std::int32_t>(tabs.size())) {
            return event->pressed != NavigationPressState::pressed;
        }
        if (event->pressed != NavigationPressState::pressed) {
            return true;
        }
        select_next_tab();
        warp_pointer_to_focus_view();
        return true;
    }
    default:
        return false;
    }
}

void TabView::set_tab_scroll_offset(std::int32_t offset) {
    if (tab_scroll_offset == offset) {
        return;
    }
    tab_scroll_offset = offset;
    invalidate_area(nullptr);
}

void TabView::set_integer_value(std::int32_t index) {
    if (integer_value() == index) {
        return;
    }
    View::set_integer_value(index);
    auto const child_count = static_cast<std::int32_t>(child_views.size());
    IntrusivePointer<View> selected;
    if (child_count >= 1) {
        auto const in_range = index >= -1 && child_count > index;
        for (std::int32_t position = 0; position != child_count; ++position) {
            auto child = child_view_at(position);
            auto const matches = in_range && index == position;
            child->set_visible(matches);
            if (matches) {
                selected = IntrusivePointer<View>::retained(child.get());
            }
        }
    }
    auto focus = retained_focus_view();
    auto hidden_focus = false;
    if (focus.get() != nullptr && contains_view(focus.get())) {
        hidden_focus = !focus->is_shown();
    }
    IntrusivePointer<View> target;
    if (selected.get() != nullptr && window != nullptr) {
        auto* found = window->find_first_focus_view(selected.get(), true);
        if (found == nullptr && !hidden_focus) {
            invalidate_area(nullptr);
            return;
        }
        target = IntrusivePointer<View>::retained(found);
    } else if (!hidden_focus) {
        invalidate_area(nullptr);
        return;
    }
    if (target.get() != focus.get()) {
        set_focus_view(target.get(), FocusReason::pointer);
    }
    invalidate_area(nullptr);
}

void TabView::refresh_selection() {
    auto const current = integer_value();
    auto const child_count = static_cast<std::int32_t>(child_views.size());
    if (current < 0 && child_count > 0) {
        this->set_integer_value(0);
        return;
    }
    if (current >= 0 && child_count == 0) {
        this->set_integer_value(-1);
        return;
    }
    for (std::int32_t position = 0; position < child_count; ++position) {
        auto child = child_view_at(position);
        child->set_visible(current == position);
    }
}

std::int32_t TabView::tab_count() const {
    return static_cast<std::int32_t>(child_views.size());
}

bool TabView::add_child_view(IntrusivePointer<View> const* child) {
    bool added = false;
    {
        auto copy = IntrusivePointer<View>::retained(child->get());
        added = View::add_child_view(&copy);
    }
    if (!added) {
        return false;
    }
    auto const size = client_size();
    Rect const area = {.x = 0, .y = 0, .width = size.width, .height = size.height};
    child->get()->set_rect(&area);
    Attachment attachment{.left = true, .right = true, .top = true, .bottom = true};
    child->get()->set_attachment(attachment);
    IntrusivePointer<TabElement> pending{new TabElement()};
    pending->owner = this;
    pending->apply_current_skin();
    pending->as_gui_object()->set_skin_style_name(skin_style_name);
    tabs.push_back(std::move(pending));
    refresh_selection();
    return true;
}

bool TabView::remove_child_view(View* child) {
    auto const removed = View::remove_child_view(child);
    if (!removed) {
        return removed;
    }
    tabs.back()->owner = nullptr;
    tabs.pop_back();
    refresh_selection();
    return removed;
}

std::int32_t TabView::index_of_tab(View const* tab) const {
    return index_of_child_view(tab);
}

void TabView::size_changed(Size const* size) {
    View::size_changed(size);
}

void TabView::paint(Graphics* graphics) {
    draw_skin(graphics, nullptr);
    auto const count = static_cast<std::int32_t>(tabs.size());
    if (count < 1) {
        return;
    }
    auto offset = tab_offset_x + tab_scroll_offset;
    auto const selected = static_cast<std::uint32_t>(integer_value());
    for (std::uint32_t position = 0; position != static_cast<std::uint32_t>(count); ++position) {
        auto child = child_view_at(static_cast<std::int32_t>(position));
        auto& tab = *tabs[position];
        auto& element = tab;
        element.selected = position == selected;
        auto pressed = false;
        if (pressed_inside) {
            pressed = position == static_cast<std::uint32_t>(pressed_tab);
        }
        element.pressed = pressed;
        auto* const element_object = element.as_gui_object();
        auto const& child_text = child->text;
        if (element_object->text != child_text) {
            element_object->set_text(child_text.c_str());
        }
        auto text_width = std::int32_t{0};
        if (font != nullptr) {
            auto const& wide = element_object->wide_text;
            text_width = static_cast<std::int32_t>(font->text_width(wide.data(), wide.size()));
        }
        element.rect.x = offset;
        element.rect.y = 0;
        element.rect.width = minimum_tab_width + text_width;
        element.rect.height = tab_height;
        graphics->set_font(font.get());
        element.paint(graphics);
        offset += element.rect.width;
    }
}

bool TabView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const*) {
    if (button != MouseButton::left) {
        return false;
    }
    if (!down) {
        if (pressed_tab == -1) {
            return false;
        }
        if (pressed_inside) {
            this->set_integer_value(pressed_tab);
            invalidate_area(nullptr);
            pressed_inside = false;
        }
        pressed_tab = -1;
        return true;
    }
    for (std::size_t position = 0; position < tabs.size(); ++position) {
        if (!tab_contains(*tabs[position], *point)) {
            continue;
        }
        if (pressed_tab == -1) {
            pressed_tab = static_cast<std::int32_t>(position);
            pressed_inside = true;
            invalidate_area(nullptr);
        }
        return true;
    }
    return false;
}

bool TabView::mouse_moved(Point const* point) {
    auto const index = pressed_tab;
    if (index == -1) {
        return false;
    }
    auto const inside = tab_contains(*tabs[index], *point);
    if (pressed_inside != inside) {
        pressed_inside = inside;
        invalidate_area(nullptr);
    }
    return true;
}

bool TabView::TabElement::is_in_state(std::int32_t state) const {
    if (state != static_cast<std::int32_t>(State::focused)) {
        return GUIRectElementObject::is_in_state(state);
    }
    if (owner == nullptr) {
        return false;
    }
    return owner->is_in_state(static_cast<std::int32_t>(State::focused));
}

Window* TabView::TabElement::containing_window() const {
    if (owner == nullptr) {
        return nullptr;
    }
    return owner->View::containing_window();
}

char const* TabView::skin_class_name() const {
    return "tabView";
}

TabView* TabView::as_tab_view() {
    return this;
}
}
