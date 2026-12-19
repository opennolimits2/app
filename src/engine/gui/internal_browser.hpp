#pragma once

#include "engine/gui/gui_view.hpp"
#include "engine/htmlbrowser/h_browser.hpp"
#include "engine/htmlbrowser/h_browser_listener.hpp"
#include "engine/htmlbrowser/h_element.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {
struct HTMLView;

struct InternalBrowser : htmlbrowser::HBrowserListener {
    HTMLView* html_view = nullptr;
    htmlbrowser::HBrowser browser;
    IntrusivePointer<htmlbrowser::HElement> pressed_link;

    explicit InternalBrowser(HTMLView* owner);
    ~InternalBrowser() override;
    void document_changed(htmlbrowser::HBrowser* source) override;
    void layout_changed(htmlbrowser::HBrowser* source, std::int32_t width, std::int32_t height) override;
    void scroll_requested(htmlbrowser::HBrowser* source, std::int32_t vertical_position) override;
};
}
