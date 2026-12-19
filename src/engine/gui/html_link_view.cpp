#include "engine/gui/html_link_view.hpp"

#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/html_view.hpp"
#include "engine/gui/internal_browser.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/htmlbrowser/h_element.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/renderer.hpp"
#include "engine/system.hpp"

#include <cstdint>
#include <string>

namespace engine::gui {
bool HTMLLinkView::accepts_focus() {
    return true;
}

HTMLLinkView::HTMLLinkView(HTMLView* owning_view, std::string const& link_url) : owner(owning_view), url(link_url) {
    flags |= static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
}

bool HTMLLinkView::mouse_cursor(Point const*, IntrusivePointer<SystemCursor>* cursor) {
    cursor->reset(SystemCursor::for_type(SystemCursorType::pointing_hand).release_ownership());
    return true;
}

bool HTMLLinkView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const*) {
    auto* const owning_view = owner;
    if (button != MouseButton::left || owning_view == nullptr) {
        return owning_view != nullptr;
    }
    Point screen;
    view_to_screen(point, &screen);
    Point local;
    owning_view->screen_to_view(&screen, &local);
    auto* const internal = owning_view->browser.get();
    if (down) {
        if (internal->pressed_link != nullptr) {
            return true;
        }
        internal->pressed_link = internal->browser.link_at(&local);
        if (internal->pressed_link != nullptr) {
            invalidate_area(nullptr);
        }
        return true;
    }
    if (internal->pressed_link == nullptr) {
        return true;
    }
    auto element = internal->browser.link_at(&local);
    if (element != internal->pressed_link) {
        internal->pressed_link.reset();
        invalidate_area(nullptr);
        return true;
    }
    internal->browser.activate_link(element.get());
    if (auto* const current = owner != nullptr ? owner->browser.get() : nullptr; current != nullptr) {
        current->pressed_link.reset();
    }
    return true;
}

bool HTMLLinkView::key_down(KeyCode key, std::int32_t, KeyAction action) {
    if (owner == nullptr) {
        return false;
    }
    if (!has_focus()) {
        return false;
    }
    if (key != KeyCode::enter && key != KeyCode::return_key && key != KeyCode::space) {
        return false;
    }
    if (action == KeyAction::pressed) {
        owner->browser->browser.follow_link(url);
    }
    return true;
}

bool HTMLLinkView::navigate(NavigationEvent const* event) {
    if (owner == nullptr) {
        return false;
    }
    if (!has_focus()) {
        return false;
    }
    if (event->command != NavigationCommand::select || event->pressed != NavigationPressState::pressed) {
        return false;
    }
    owner->browser->browser.follow_link(url);
    return true;
}

char const* HTMLLinkView::skin_class_name() const {
    return "htmlLinkView";
}
}
