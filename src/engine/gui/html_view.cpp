#include "engine/gui/html_view.hpp"

#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/html_link_view.hpp"
#include "engine/gui/internal_browser.hpp"
#include "engine/htmlbrowser/h_element.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/renderer.hpp"
#include "engine/system.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace engine::gui {
bool HTMLView::accepts_focus() {
    return true;
}

void HTMLView::detach_link_views() {
    for (auto const& link : link_views) {
        link->owner = nullptr;
        remove_child_view(link.get());
    }
}

HTMLView::HTMLView() {
    browser = std::make_unique<InternalBrowser>(this);
    background_color = 0xffffffff;
    foreground_color = 0xff000000;
    flags &= ~static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
}

HTMLView::~HTMLView() {
    detach_link_views();
    link_views.clear();
    browser.reset();
}

void HTMLView::string_value_changed() {
    View::string_value_changed();
    auto* const target = &browser->browser;
    target->open(string_value().c_str());
}

void HTMLView::size_changed(Size const* size) {
    Rect visible;
    if (!visible_rect(&visible)) {
        visible.width = 0;
        visible.height = 0;
    }
    Size const visible_size{.width = visible.width, .height = visible.height};
    browser->browser.set_sizes(&visible_size, size);
}

void HTMLView::page_size_changed(Size const* page) {
    Size const view_size{.width = rect.width, .height = rect.height};
    browser->browser.set_sizes(page, &view_size);
}

void HTMLView::paint(Graphics* graphics) {
    browser->browser.paint(graphics);
}

bool HTMLView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const*) {
    if (button == MouseButton::right) {
        if (!down) {
            return false;
        }
        browser->browser.show_context_menu();
        return true;
    }
    if (button != MouseButton::left) {
        return false;
    }
    if (!down) {
        mouse_pressed = false;
        return false;
    }
    if (browser->browser.begin_selection(point)) {
        invalidate_area(nullptr);
    }
    set_focused(true);
    mouse_pressed = true;
    return true;
}

bool HTMLView::mouse_moved(Point const* point) {
    if (!mouse_pressed) {
        return false;
    }
    if (!browser->browser.update_selection(point)) {
        return false;
    }
    invalidate_area(nullptr);
    return true;
}

bool HTMLView::mouse_double_click(MouseButton button, Point const* point) {
    if (button == MouseButton::left && browser->browser.select_word_at(point)) {
        invalidate_area(nullptr);
    }
    return button == MouseButton::left;
}

bool HTMLView::key_down(KeyCode key, std::int32_t, KeyAction action) {
    if (!has_focus()) {
        return false;
    }
    auto const modifier_pressed = is_key_pressed(System::shortcut_modifier_key());
    if (key != KeyCode::c || !modifier_pressed) {
        return false;
    }
    if (!can_copy()) {
        return false;
    }
    if (action == KeyAction::pressed) {
        browser->browser.copy_selected_text();
    }
    return true;
}

bool HTMLView::can_copy() const {
    return browser->browser.has_selected_text();
}

void HTMLView::copy() {
    browser->browser.copy_selected_text();
}

htmlbrowser::HBrowser* HTMLView::html_browser() {
    return &browser->browser;
}

void HTMLView::rebuild_link_views() {
    detach_link_views();
    link_views.clear();
    auto* const target = &browser->browser;
    auto const count = target->link_count();
    for (std::int32_t index = 0; index < count; ++index) {
        Point offset;
        auto element = target->link_by_index(index, &offset);
        if (element.get() == nullptr) {
            continue;
        }
        auto* const link_element = element.get();
        if (link_element->is_link == 0) {
            continue;
        }
        auto link = create_link_view(link_element->name);
        Rect const rect{
            .x = offset.x + link_element->rect.x,
            .y = offset.y + link_element->rect.y,
            .width = link_element->rect.width,
            .height = link_element->rect.height,
        };
        link->set_rect(&rect);
        link_views.push_back(link);
        auto added = IntrusivePointer<View>::retained(link.get());
        add_child_view(&added);
    }
}

IntrusivePointer<HTMLLinkView> HTMLView::create_link_view(std::string const& url) {
    return IntrusivePointer<HTMLLinkView>{new HTMLLinkView(this, url)};
}

char const* HTMLView::skin_class_name() const {
    return "html";
}

HTMLView* HTMLView::as_html_view() {
    return this;
}
}
