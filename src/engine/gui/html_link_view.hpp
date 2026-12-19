#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/htmlbrowser/h_browser.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <string>

namespace engine::gui {
struct HTMLView;

struct HTMLLinkView : View {
    HTMLLinkView(HTMLView* owning_view, std::string const& link_url);

    char const* skin_class_name() const override;
    bool mouse_cursor(Point const* point, IntrusivePointer<SystemCursor>* cursor) override;
    bool accepts_focus() override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    bool navigate(NavigationEvent const* event) override;

    HTMLView* owner = nullptr;
    std::string url;
};
}
