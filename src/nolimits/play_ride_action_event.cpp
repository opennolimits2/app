#include "nolimits/play_ride_action_event.hpp"

#include "engine/matrix.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/view_origin.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>

namespace nolimits {
namespace {
constexpr std::int32_t STATION_VIEW_TRANSITION = 6;
}

bool PlayRideActionEvent::update(float) {
    if (action == RideAction::next_ride) {
        auto* const play = Play::instance();
        if (play == nullptr) {
            return true;
        }
        auto const count = play->rides.size();
        if (static_cast<std::int32_t>(count) < 2) {
            return true;
        }
        auto const current = play->current_ride_index;
        if (current < 0) {
            return true;
        }
        if (count <= static_cast<std::uint64_t>(static_cast<std::uint32_t>(current))) {
            return true;
        }
        auto const next = static_cast<std::uint32_t>(current + 1) >= static_cast<std::uint32_t>(count) ? 0 : current + 1;
        auto const selected = count > static_cast<std::uint64_t>(static_cast<std::uint32_t>(next)) ? next : -1;
        play->current_ride_index = selected;
        if (selected == current || count == 0) {
            return true;
        }
        play->mark_active_ride(selected);
        return true;
    }
    if (action == RideAction::next_train) {
        auto* const play = Play::instance();
        if (play == nullptr) {
            return true;
        }
        auto const index = play->current_ride_index;
        if (index < 0) {
            return true;
        }
        if (static_cast<std::uint64_t>(static_cast<std::uint32_t>(index)) >= play->rides.size()) {
            return true;
        }
        auto* const ride = play->rides[static_cast<std::size_t>(index)].get();
        if (ride == nullptr) {
            return true;
        }
        ride->select_next_train();
        return true;
    }
    if (action != RideAction::nearest_station) {
        return true;
    }
    auto* const play = Play::instance();
    auto* const views = play_views_instance();
    if (play == nullptr || views == nullptr) {
        return true;
    }
    if (play->rides.begin() == play->rides.end()) {
        return true;
    }
    auto const view_position = views->camera_setup.head_position;
    NLCoaster const* nearest_coaster = nullptr;
    auto nearest_distance = std::numeric_limits<float>::max();
    engine::Matrix4x3rm<float> nearest_location;
    for (auto const& ride : play->rides) {
        auto const* const coaster = ride->coaster.get();
        if (coaster == nullptr) {
            continue;
        }
        auto const* const intern = coaster->intern.get();
        if (intern == nullptr) {
            continue;
        }
        for (auto const& location : intern->control_panel_frames) {
            auto const offset_x = location.rows[0][3] - view_position.x;
            auto const offset_y = location.rows[1][3] - view_position.y;
            auto const offset_z = location.rows[2][3] - view_position.z;
            auto const distance = offset_x * offset_x + offset_y * offset_y + offset_z * offset_z;
            if (distance < nearest_distance) {
                nearest_location = location;
                nearest_coaster = coaster;
                nearest_distance = distance;
            }
        }
    }
    if (nearest_coaster == nullptr) {
        return true;
    }
    auto location = nearest_location;
    location.translate_locally(0.0f, 0.1f, 0.6f);
    ViewOrigin origin;
    origin.position = {.x = location.rows[0][3], .y = location.rows[1][3], .z = location.rows[2][3]};
    origin.direction = {.x = -location.rows[0][2], .y = -location.rows[1][2], .z = -location.rows[2][2]};
    origin.up = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    origin.tight_ground_margin = true;
    origin.loose_ground_margin = true;
    origin.blend_transition = false;
    views->switch_to_fly_view(nullptr, STATION_VIEW_TRANSITION);
    views->switch_to_walk_view(&origin, STATION_VIEW_TRANSITION);
    return true;
}
}
