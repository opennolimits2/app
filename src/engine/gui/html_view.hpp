#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/html_link_view.hpp"
#include "engine/gui/internal_browser.hpp"
#include "engine/htmlbrowser/h_browser.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::gui {
struct HTMLView;
struct HTMLLinkView;

struct HTMLView : View {
    HTMLView();
    ~HTMLView() override;

    char const* skin_class_name() const override;
    bool can_copy() const override;
    void copy() override;
    bool accepts_focus() override;
    void paint(Graphics* graphics) override;
    void size_changed(Size const* size) override;
    void page_size_changed(Size const* page) override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    bool mouse_double_click(MouseButton button, Point const* point) override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    HTMLView* as_html_view() override;
    void string_value_changed() override;

    std::unique_ptr<InternalBrowser> browser;
    std::vector<IntrusivePointer<HTMLLinkView>> link_views;
    bool mouse_pressed = false;

    void rebuild_link_views();
    htmlbrowser::HBrowser* html_browser();
    IntrusivePointer<HTMLLinkView> create_link_view(std::string const& url);
    void detach_link_views();
};
}
