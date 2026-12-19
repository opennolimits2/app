#include "nolimits/ride_control_lamp.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/control_panel_lamp_view.hpp"
#include "nolimits/control_panel_view.hpp"
#include "nolimits/main.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
void RideControlLamp::set_lit(bool new_lit) {
    if (lit == new_lit) {
        return;
    }
    lit = new_lit;
    if (lamp_view == nullptr) {
        return;
    }
    lamp_view->set_boolean_value(blink_lit || new_lit);
}

void RideControlLamp::set_blinking(bool new_blinking) {
    blinking = new_blinking;
    if (!new_blinking) {
        blink_lit = false;
    }
}

void RideControlLamp::reset() {
    lamp_view.reset();
    lit = false;
    blink_lit = false;
    blinking = false;
}

void RideControlLamp::create(engine::JobState* job, engine::gui::BitmapLoader* bitmap_loader, engine::gui::View* container, engine::gui::Rect const& area) {
    {
        std::string const empty_identifier;
        lamp_view.reset(new ControlPanelLampView(job, bitmap_loader, ControlPanelColor::orange, empty_identifier));
    }
    auto const view = lamp_view;
    engine::gui::set_rect(*view, area);
    container->add_child(view.get());
}
}
