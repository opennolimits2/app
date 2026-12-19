#pragma once

#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/image_map_view.hpp"
#include "nolimits/control_panel_view.hpp"

#include <string>

namespace nolimits {
struct ControlPanelLampView : engine::gui::ImageMapView {
    ControlPanelLampView(engine::JobState* job, engine::gui::BitmapLoader* bitmap_loader, ControlPanelColor color, std::string const& identifier);

    void set_boolean_value(bool value) override;
    void load_lamp_images(engine::JobState* job, char const* off_path, char const* on_path);
};
}
