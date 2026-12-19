#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_properties_dialog.hpp"

#include <cstdint>

namespace nolimits {
struct SwitchTrackDialog : SpecialTrackPropertiesDialog {
    SwitchTrackDialog();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    std::int32_t default_track;
    std::int32_t current_track;
    SwitchTrackSides direction;
    SwitchMotion style;
    std::int32_t display_structure;
    bool can_shift_left_right = false;
    bool can_shift_others = false;
    bool can_rotate_left_right_horizontal = false;
    bool can_rotate_left_right_vertical = false;
    bool can_rotate_others_vertical = false;
    bool can_rotate_others_horizontal = false;

    void update_style_controls();
};
}
