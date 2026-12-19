#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/vector.hpp"
#include "nolimits/special_track.hpp"

#include <string>

namespace nolimits {
struct SpecialTrackProperties {
    std::string name;
    engine::Vector3<double> position;
    engine::Vector3<double> rotation;
    float switch_time = 0;
    bool locked = false;

    void copy_properties(SpecialTrackProperties const& source);
};
}
