#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/htmlbrowser/h_browser.hpp"
#include "engine/htmlbrowser/h_element.hpp"
#include "engine/htmlbrowser/h_browser_listener.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/gui/html_view.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::gui {
struct HTMLView;
struct HTMLLinkView;
struct Graphics;
struct NavigationEvent;

IntrusivePointer<HTMLView> create_html_view();

}
