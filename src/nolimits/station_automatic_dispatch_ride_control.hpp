#pragma once

#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/base_two_state_switch_ride_control.hpp"
#include "nolimits/control_panel_layout.hpp"
#include "nolimits/control_panel_view.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
struct StationStateMachine;

struct StationAutomaticDispatchRideControl : BaseTwoStateSwitchRideControl {
    StationStateMachine const* station = nullptr;
    std::string label;

    StationAutomaticDispatchRideControl(char const* new_label, StationStateMachine const* new_station);
    std::int32_t control_value() override;
    bool set_control_value(std::int32_t value) override;
    void build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t unused,
                     std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                     engine::gui::BitmapLoader* bitmap_loader) override;
};
}
