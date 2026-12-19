#pragma once

#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/control_panel_layout.hpp"
#include "nolimits/control_panel_view.hpp"
#include "nolimits/ride_control.hpp"
#include "nolimits/ride_control_button.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
struct PlayEventList;
struct StationStateMachine;

struct StationPlatformRideControl : RideControl {
    StationStateMachine const* station = nullptr;
    RideControlButton first_button;
    RideControlButton second_button;

    explicit StationPlatformRideControl(StationStateMachine const* new_station);
    ~StationPlatformRideControl() override;
    void update(std::uint32_t time, PlayEventList** events) override;
    void button_pressed(std::int32_t button) override;
    void build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t unused,
                     std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                     engine::gui::BitmapLoader* bitmap_loader) override;
};
}
