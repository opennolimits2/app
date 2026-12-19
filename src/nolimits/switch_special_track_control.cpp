#include "nolimits/switch_special_track_control.hpp"

#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play.hpp"
#include "nolimits/ride_control.hpp"
#include "nolimits/ride_control_button.hpp"
#include "nolimits/special_track.hpp"

#include <cstdint>
#include <string>
#include <utility>

namespace nolimits {
void SwitchSpecialTrackControl::update(std::uint32_t time, PlayEventList**) {
    auto const* const track = special_track;
    auto const* const owner = track->owner_coaster;
    auto const first_available = track->state_one_selected && track->can_manual_switch_direction;
    auto const second_available = track->state_zero_selected && track->can_manual_switch_direction;
    if (owner->paused) {
        for (auto* button : {&first_button, &second_button}) {
            button->enable(false, "Pause is activated");
            button->set_blinking(false);
            button->update(time);
        }
        return;
    }
    auto const manual_mode = owner->block_mode == BlockMode::manual || owner->block_mode == BlockMode::full_manual;
    auto const blocked_by_mode = owner->emergency_stop || !manual_mode;
    auto const blocked = blocked_by_mode || !owner->running;
    auto const* const blocked_reason = blocked_by_mode ? (owner->emergency_stop ? "Emergency Stop is activated" : "Coaster needs to be in manual mode")
                                                       : "Coaster needs to be reset";
    auto const apply = [&](RideControlButton& button, bool available) {
        auto const enabled = !blocked && available;
        button.enable(enabled, blocked ? blocked_reason : (available ? nullptr : "Already in this switching position or a train is moving near the switching region"));
        button.set_blinking(enabled);
        button.update(time);
    };
    apply(first_button, first_available);
    apply(second_button, second_available);
}

void SwitchSpecialTrackControl::button_pressed(std::int32_t button) {
    if (button == 1) {
        special_track->request_manual_switch(ManualSwitchRequest::next_state);
        second_button.flash_pressed();
        return;
    }
    if (button != 0) {
        return;
    }
    special_track->request_manual_switch(ManualSwitchRequest::previous_state);
    first_button.flash_pressed();
}

SwitchSpecialTrackControl::SwitchSpecialTrackControl(std::string new_label, NLCoaster* new_coaster, NLSpecialTrack* new_special_track)
    : RideControl(RideControlCategory::special_track), coaster(engine::IntrusivePointer<NLCoaster>::retained(new_coaster)), special_track(new_special_track), label(std::move(new_label)) {
    sanitize_ride_control_label(label);
}

SwitchSpecialTrackControl::~SwitchSpecialTrackControl() = default;
}
