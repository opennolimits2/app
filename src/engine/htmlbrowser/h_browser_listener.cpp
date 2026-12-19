#include "engine/htmlbrowser/h_browser_listener.hpp"

#include <cstdint>

namespace engine::htmlbrowser {

void HBrowserListener::layout_changed(HBrowser*, std::int32_t, std::int32_t) {
}

void HBrowserListener::scroll_requested(HBrowser*, std::int32_t) {
}

}
