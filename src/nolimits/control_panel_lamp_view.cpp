#include "nolimits/control_panel_lamp_view.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui.hpp"
#include "nolimits/control_panel_view.hpp"

#include <array>
#include <string>

namespace nolimits {
void ControlPanelLampView::load_lamp_images(engine::JobState* job, char const* off_path, char const* on_path) {
    {
        engine::FilePath const path(off_path);
        load_image(*job, path, 0);
    }
    {
        engine::FilePath const path(on_path);
        load_image(*job, path, 1);
    }
}

ControlPanelLampView::ControlPanelLampView(engine::JobState* job, engine::gui::BitmapLoader* bitmap_loader, ControlPanelColor color,
                                               std::string const& identifier) {
    set_fix_alpha(true);
    set_identifier_string(identifier);
    set_bitmap_loader(bitmap_loader);
    reserve_images(2);
    if (color == ControlPanelColor::green) {
        load_lamp_images(job, "base:data/coaster/controlpanel/rendered/lamp1_green_off.png", "base:data/coaster/controlpanel/rendered/lamp1_green_on.png");
    } else if (color == ControlPanelColor::blue) {
        load_lamp_images(job, "base:data/coaster/controlpanel/rendered/lamp1_blue_off.png", "base:data/coaster/controlpanel/rendered/lamp1_blue_on.png");
    } else if (color == ControlPanelColor::orange) {
        load_lamp_images(job, "base:data/coaster/controlpanel/rendered/lamp1_orange_off.png", "base:data/coaster/controlpanel/rendered/lamp1_orange_on.png");
    } else {
        load_lamp_images(job, "base:data/coaster/controlpanel/rendered/lamp1_red_off.png", "base:data/coaster/controlpanel/rendered/lamp1_red_on.png");
        }
}

void ControlPanelLampView::set_boolean_value(bool value) {
    set_integer_value(value);
}
}
