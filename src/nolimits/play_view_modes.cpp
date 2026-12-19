#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/settings.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr auto view_cycle_length = 5;

PlayViewCycleSlot next_cycle_slot(PlayViewCycleSlot slot) {
    auto const next = static_cast<std::int32_t>(slot) + 1;
    return next == view_cycle_length ? PlayViewCycleSlot::ride : static_cast<PlayViewCycleSlot>(next);
}

}

void cycle_view_mode() {
    auto const head_mounted = head_mounted_mode();
    auto index = PlayViewCycleSlot::ride;
    auto kind = PlayViewType::walk;
    auto* const views = play_views_instance();
    if (views == nullptr) {
        return;
    }
    auto const state = views->cycle_state(&kind, &index);
    if (state == ViewCycleState::external_ride) {
        return;
    }
    if (state != ViewCycleState::cycling) {
        if (kind == PlayViewType::walk) {
            views->switch_to_fly_view(nullptr, 0);
        } else {
            views->switch_to_walk_view(nullptr, 0);
        }
        return;
    }
    if (!head_mounted) {
        switch (next_cycle_slot(index)) {
        case PlayViewCycleSlot::fly_by:
            play_views_instance()->switch_to_fly_by_view(0);
            return;
        case PlayViewCycleSlot::target_automatic_zoom:
            play_views_instance()->set_target_view_automatic_zoom(true);
            play_views_instance()->switch_to_target_view(0);
            return;
        case PlayViewCycleSlot::target_manual_zoom:
            play_views_instance()->set_target_view_automatic_zoom(false);
            play_views_instance()->switch_to_target_view(0);
            return;
        case PlayViewCycleSlot::pursuit:
            play_views_instance()->switch_to_pursuit_view(0);
            return;
        default:
            play_views_instance()->switch_to_ride_view(0);
            return;
        }
    }
    auto* const settings = mutable_settings();
    auto candidate = index;
    for (;;) {
        candidate = next_cycle_slot(candidate);
        if (candidate == PlayViewCycleSlot::target_automatic_zoom || candidate == PlayViewCycleSlot::target_manual_zoom) {
            continue;
        }
        if (candidate == PlayViewCycleSlot::fly_by) {
            if (settings->vr_comfort5) {
                play_views_instance()->switch_to_fly_by_view(0);
                return;
            }
            continue;
        }
        if (candidate != PlayViewCycleSlot::pursuit) {
            play_views_instance()->switch_to_ride_view(0);
            return;
        }
        if (settings->vr_comfort6) {
            play_views_instance()->switch_to_pursuit_view(0);
            return;
        }
    }
}

}
