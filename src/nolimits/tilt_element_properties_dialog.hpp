#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_properties_dialog.hpp"

#include <cstdint>

namespace nolimits {
struct TiltElementPropertiesDialog : SpecialTrackPropertiesDialog {
    TiltElementPropertiesDialog();

    bool handle_pressed(engine::gui::GUIObject* source) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    double final_angle;
    double pre_delay;
    double post_delay;
    double length;
    std::int32_t display_structure;
};
}
