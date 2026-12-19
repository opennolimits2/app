#pragma once

#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/control_panel_view.hpp"
#include "nolimits/ride_control.hpp"

#include <cstdint>

namespace nolimits {
struct PlayEventList;

struct BaseTwoStateSwitchRideControl : RideControl {
    engine::IntrusivePointer<engine::gui::View> switch_view;

    explicit BaseTwoStateSwitchRideControl(RideControlCategory new_category) : RideControl(new_category) {}
    ~BaseTwoStateSwitchRideControl() override;
    void update(std::uint32_t time, PlayEventList** events) override;
    void value_changed(std::int32_t button, double value) override;
    virtual std::int32_t control_value() = 0;
    virtual bool set_control_value(std::int32_t value) = 0;
};
}
