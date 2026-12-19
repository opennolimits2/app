#include "nolimits/play.hpp"

#include "engine/scalar_math.hpp"
#include "engine/stereo_view_setup.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_menu_holder.hpp"
#include "nolimits/main_menu_teleport_arc.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/play_frame.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/player_walk_view.hpp"
#include "nolimits/settings.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::array<PlayTurnState, 4> TURN_PENDING_BY_MODE = {PlayTurnState::snap_turn, PlayTurnState::snap_turn, PlayTurnState::snap_turn,
                                                             PlayTurnState::eased_snap_turn};

constexpr std::array<float, 4> TURN_DELAY_BY_MODE = {0.1f, 0.06f, 0.0f,
                                                     0.35f};

constexpr std::array<float, 4> TURN_DURATION_BY_MODE = {0.1f, 0.06f,
                                                        0.35f, 0.35f};

constexpr std::array<float, 4> TELEPORT_TARGET_DELAYS = {0.1f, 0.06f, 0.0f,
                                                         0.25f};

constexpr std::array<PlayTurnState, 4> TELEPORT_TARGET_PENDING = {PlayTurnState::teleport, PlayTurnState::teleport, PlayTurnState::teleport,
                                                                PlayTurnState::eased_teleport};
}

bool PlayTurnGesture::update(float const* stick, std::uint32_t index) {
    auto const gate = !head_mounted_mode() || settings()->vr_comfort7 == 0;
    if (active) {
        if (stick_index != index) {
            return true;
        }
        if (std::fabs(stick[0]) < 0.45f) {
            active = false;
        }
        return true;
    }
    auto const pending = turn_pending != PlayTurnState::idle;
    if (pending || gate) {
        return pending;
    }
    auto* const views = play_views_instance();
    if (views == nullptr || views->ignore_input) {
        return false;
    }
    if (!views->is_fly_view() && !views->is_walk_view()) {
        return false;
    }
    if (!(std::fabs(stick[0]) >= 0.5f)) {
        return true;
    }
    auto const mode_offset = static_cast<std::uint32_t>(settings()->vr_comfort7 - 1);
    auto pending_turns = PlayTurnState::snap_turn;
    auto turn_delay = 0.0f;
    auto turn_duration = 0.35f;
    if (mode_offset <= 3) {
        pending_turns = TURN_PENDING_BY_MODE[mode_offset];
        turn_delay = TURN_DELAY_BY_MODE[mode_offset];
        turn_duration = TURN_DURATION_BY_MODE[mode_offset];
    }
    turn_pending = pending_turns;
    elapsed = 0;
    delay = turn_delay;
    duration = turn_duration;
    finished = false;
    angle = stick[0] < 0 ? -engine::radians(36.0f) : engine::radians(36.0f);
    start_yaw = views->walk_view_yaw();
    active = true;
    stick_index = static_cast<std::uint8_t>(index);
    return true;
}

bool PlayTurnGesture::update_teleport(float const* stick, std::uint32_t index) {
    auto const fast = head_mounted_mode() && head_mounted_pointer_active;
    auto const gate = fast ? settings()->vr_comfort8 == 0 : true;
    if (aiming) {
        if (stick_index != index) {
            return true;
        }
        auto const length = std::sqrt(stick[0] * stick[0] + stick[1] * stick[1]);
        if (!(length < 0.45f)) {
            angle = std::atan2(stick[0], stick[1]);
            return true;
        }
        aiming = false;
        if (auto* const main = Main::instance(); main != nullptr && main->head_mounted_main_menu != nullptr) {
            main->head_mounted_main_menu->reset_teleport_arc();
        }
        auto* const views = play_views_instance();
        if (!target_valid || views == nullptr) {
            turn_pending = PlayTurnState::idle;
            return true;
        }
        auto const mode = static_cast<std::uint8_t>(settings()->vr_comfort8 - 1);
        if (mode > 3) {
            turn_pending = PlayTurnState::idle;
            return true;
        }
        turn_pending = TELEPORT_TARGET_PENDING[mode];
        elapsed = 0;
        delay = TELEPORT_TARGET_DELAYS[mode];
        duration = 0.3f;
        finished = false;
        start_yaw = views->walk_view_yaw();
        views->walk_view.play_platform_step_sound();
        return true;
    }
    auto const pending = turn_pending != PlayTurnState::idle;
    if (pending || gate) {
        return pending;
    }
    auto* const views = play_views_instance();
    if (views == nullptr) {
        return false;
    }
    if (views->ignore_input) {
        return false;
    }
    if (!views->is_fly_view() && !views->is_walk_view()) {
        return false;
    }
    if (!(stick[1] >= 0.5f)) {
        return true;
    }
    aiming = true;
    target_valid = false;
    stick_index = static_cast<std::uint8_t>(index);
    angle = std::atan2(stick[0], stick[1]);
    turn_pending = PlayTurnState::aiming_teleport;
    return true;
}

void PlayTurnGesture::apply(PlayViews* views, engine::StereoViewSetup* setup) {
    target_position = {};
    target_valid = false;
    auto* const main = Main::instance();
    if (main == nullptr) {
        return;
    }
    auto* const menu = main->head_mounted_main_menu.get();
    if (menu == nullptr) {
        return;
    }
    engine::Vector3<float> position;
    engine::Vector3<float> aim;
    engine::Vector3<float> direction;
    auto const hand_found = stick_index != 0 ? menu->content->second_layer.hand_rays(setup, &position, &aim, &direction)
                                                       : menu->content->first_layer.hand_rays(setup, &position, &aim, &direction);
    if (!hand_found) {
        return;
    }
    engine::Vector3<float> const forward = {.x = -setup->head_camera.rows[0][2], .y = -setup->head_camera.rows[1][2], .z = -setup->head_camera.rows[2][2]};
    auto const yaw = std::atan2(forward.x, -forward.z) + angle;
    auto const* const arc =
        update_teleport_arc(menu, views->is_fly_view(), &forward, &position, &aim, &direction, position.y - 15.0f, yaw);
    target_valid = arc->marker_valid;
    target_position = arc->marker_position;
}
}
