#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_properties_dialog.hpp"

#include <cstdint>

namespace nolimits {
struct TransferTableDialog : SpecialTrackPropertiesDialog {
    TransferTableDialog();

    bool handle_pressed(engine::gui::GUIObject* source) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    double length;
    double distance;
    double drop_angle;
    std::int32_t minimum_track_count;
    std::int32_t maximum_track_count;
    std::int32_t track_count;
    std::int32_t default_track;
    std::int32_t current_track;
    std::int32_t display_structure;
};
}
