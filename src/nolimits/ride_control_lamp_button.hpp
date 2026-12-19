#pragma once

#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/control_panel_layout.hpp"
#include "nolimits/control_panel_view.hpp"
#include "nolimits/ride_control_button.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
struct RideControlLampButton {
    engine::IntrusivePointer<engine::gui::View> lamp_view;
    bool blink_lit = false;
    bool blinking = false;
    bool lit = false;
    RideControlButton button;

    void update(std::uint32_t time);
    void set_lit(bool new_lit);
    void build_row(engine::JobState* job, engine::RefObject* event_callback, std::string const& identifier, engine::gui::BitmapLoader* bitmap_loader,
                   ControlPanelColor button_color, ControlPanelColor lamp_color, ControlPanelLayout const* layout, std::int32_t x, std::int32_t y,
                   engine::gui::View* container, char const* text);
};
}
