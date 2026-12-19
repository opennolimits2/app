#pragma once

#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/ride_control.hpp"

#include <string>

namespace nolimits {
struct NLCoaster;

struct DeviceControl : RideControl {
    engine::IntrusivePointer<NLCoaster> coaster;
    std::string name;

    DeviceControl(std::string const& new_name, NLCoaster* new_coaster);
    ~DeviceControl() override;
};
}
