#include "engine/gui/internal_browser.hpp"

#include "engine/gui/html_view.hpp"
#include "engine/htmlbrowser/h_element.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {
InternalBrowser::InternalBrowser(HTMLView* owner) : html_view(owner) {
    browser.add_listener(this);
}

InternalBrowser::~InternalBrowser() {
    browser.remove_listener(this);
    html_view = nullptr;
}

void InternalBrowser::document_changed(htmlbrowser::HBrowser*) {
    if (html_view != nullptr) {
        html_view->rebuild_link_views();
    }
}

void InternalBrowser::layout_changed(htmlbrowser::HBrowser*, std::int32_t width, std::int32_t height) {
    pressed_link.reset();
    if (html_view == nullptr) {
        return;
    }
    html_view->set_preferred_size(width, height);
    html_view->rebuild_link_views();
}

void InternalBrowser::scroll_requested(htmlbrowser::HBrowser*, std::int32_t vertical_position) {
    if (html_view == nullptr) {
        return;
    }
    Point const position{.x = 0, .y = vertical_position};
    html_view->scroll_parent_to(&position);
}
}
