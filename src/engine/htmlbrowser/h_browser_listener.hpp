#pragma once

#include <cstdint>

namespace engine::htmlbrowser {
struct HBrowser;

struct HBrowserListener {
    virtual ~HBrowserListener() = default;
    virtual void document_changed(HBrowser* browser) = 0;
    virtual void layout_changed(HBrowser* browser, std::int32_t width, std::int32_t height);
    virtual void scroll_requested(HBrowser* browser, std::int32_t position);
};
}
