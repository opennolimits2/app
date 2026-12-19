#pragma once

#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/image_map_view.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/control_panel_knob_view.hpp"

#include <array>
#include <string>

namespace nolimits {
struct ControlPanel13StateSwitchView : ControlPanelKnobView {
    ControlPanel13StateSwitchView(engine::JobState* job, engine::RefObject* event_callback, std::string const& identifier,
                                    engine::gui::BitmapLoader* bitmap_loader);
};
}
