#pragma once

#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/image_map_view.hpp"
#include "nolimits/control_panel_view.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
struct ControlPanelButtonView : engine::gui::ImageMapView {
    ControlPanelButtonView(engine::JobState* job, engine::RefObject* event_callback, std::string const& identifier, engine::gui::BitmapLoader* bitmap_loader,
                             ControlPanelButtonStyle button_style, ControlPanelColor color, bool has_off_up_image, bool has_off_down_image, bool has_on_up_image, bool has_on_down_image);

    bool accepts_focus() override;
    void paint(engine::gui::Graphics* graphics) override;
    bool key_down(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action) override;
    bool navigate(engine::gui::NavigationEvent const* event) override;
    void load_button_image(engine::JobState* job, engine::FilePath& path, char const* prefix, char const* suffix, std::int32_t value);
};
}
