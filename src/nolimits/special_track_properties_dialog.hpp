#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/vector.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_properties.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
struct SpecialTrackPropertiesDialog : engine::gui::Dialog {
    SpecialTrackProperties properties;

    void edit_properties();
};

}
