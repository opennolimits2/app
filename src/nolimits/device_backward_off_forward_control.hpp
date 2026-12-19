#pragma once

#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/control_panel_layout.hpp"
#include "nolimits/control_panel_view.hpp"
#include "nolimits/device_control.hpp"
#include "nolimits/ride_control_lamp.hpp"
#include "nolimits/ride_control_lamp_button.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
struct NLCoaster;
struct BwdOffFwdSwitchableDevice;
struct PlayEventList;

struct DeviceBackwardOffForwardControl : DeviceControl {
    engine::IntrusivePointer<engine::gui::View> speed_view;
    RideControlLampButton lamp_button;
    RideControlLamp second_lamp;
    BwdOffFwdSwitchableDevice* device = nullptr;
    bool has_speed_switch = false;

    DeviceBackwardOffForwardControl(std::string const& new_name, NLCoaster* new_coaster, BwdOffFwdSwitchableDevice* new_device,
                                      bool new_has_speed_switch);
    ~DeviceBackwardOffForwardControl() override;
    void update(std::uint32_t time, PlayEventList** events) override;
    void build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t indent_level,
                     std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                     engine::gui::BitmapLoader* bitmap_loader) override;
    void button_pressed(std::int32_t button) override;
    void value_changed(std::int32_t button, double value) override;
};
}
