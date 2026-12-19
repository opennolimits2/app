#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_properties.hpp"

namespace nolimits {
struct BasicSpecialTrackPropertiesDialog : engine::gui::Dialog {
    BasicSpecialTrackPropertiesDialog();

    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;

    SpecialTrackProperties properties;
};
}
