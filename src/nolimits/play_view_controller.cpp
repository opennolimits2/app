#include "nolimits/play_view_controller.hpp"

#include "engine/graph_tools.hpp"
#include "engine/perspective_shadow_map_manager.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_query.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/user_interface.hpp"

#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <utility>

namespace nolimits {
bool PlayViewController::can_switch_to(PlayViewType type) const {
    auto index = static_cast<unsigned>(type);
    if (index <= static_cast<unsigned>(PlayViewType::walk) && ((1u << index) & ((1u << static_cast<unsigned>(PlayViewType::editor_fly)) |
                                       (1u << static_cast<unsigned>(PlayViewType::fly_by)) | (1u << static_cast<unsigned>(PlayViewType::walk)))) != 0) {
        return true;
    }
    return transition == PlayViewTransition::none;
}

void PlayViewController::set_view(PlayView* view, PlayViewType type, std::int32_t transition_request, ViewOrigin const* origin) {
    constexpr auto EYE_BOX_WIDENING = 1.01f;
    auto const virtual_reality = head_mounted_mode();
    std::int32_t mode = transition_request;
    if (virtual_reality && transition_request != 0) {
        mode = transition_request == 3 ? 4 : transition_request;
    } else if (virtual_reality) {
        if (current_view == nullptr) {
            mode = 4;
        } else if (current_view == view && current_type == type) {
            mode = type == PlayViewType::external_ride ? 7 : 0;
        } else if (type == PlayViewType::fly && current_type == PlayViewType::walk) {
            mode = 6;
        } else {
            mode = 5 + (current_type == PlayViewType::fly && type == PlayViewType::walk ? 1 : 0);
        }
    } else if (current_view == nullptr) {
        mode = 3;
    } else if (transition_request == 0) {
        mode = type == PlayViewType::external_ride ? 7 : 0;
    }
    auto const previous_ride_camera = ride_camera;
    next_view = view;
    next_type = type;
    if (view != nullptr && origin != nullptr) {
        auto placed = *origin;
        clamp_to_camera_bounds(placed.position);
        engine::AxisAlignedBoundingBox box;
        ViewOrigin::eye_collision_box(box, placed.position);
        box.center = placed.position;
        box.half_extents.x = box.half_extents.x * EYE_BOX_WIDENING;
        box.half_extents.y = 0.05f;
        box.half_extents.z = box.half_extents.z * EYE_BOX_WIDENING;
        constexpr auto GROUND_SWEEP_DEPTH = -557.0f;
        engine::SceneQuery query(std::numeric_limits<float>::max());
        query.mode = engine::SceneQueryMode::skip_non_solid;
        engine::AlignedSweep const sweep = {.box = box, .direction = {.x = 0.0f, .y = GROUND_SWEEP_DEPTH, .z = 0.0f}, .reports_initial_overlap = true};
        if (engine::query_scene_aligned(&sweep, &query)) {
            auto const hit_height = query.distance * GROUND_SWEEP_DEPTH + box.center.y;
            placed.position.y = hit_height + 0.02f;
            eye_position_from_ground(placed.position, false, 0.0f, placed.position);
            clamp_view_origin(placed);
        }
        view->look(placed.position, placed.direction);
        if (placed.blend_transition && (mode & 0xfd) != 1 && (mode & 0xff) != 4) {
            mode = 2;
        }
    }
    if ((mode & 0xff) == 2 && virtual_reality) {
        mode = 5;
    }
    auto const copy_transition_state = [&] {
        transition_matrix = view_matrix;
        transition_position = view_position;
        transition_progress = 0;
        transition_valid = view_valid;
        transition_from_ride_camera = previous_ride_camera;
    };
    switch (mode & 0xff) {
    case 2:
        transition_pending = true;
        transition = PlayViewTransition::blend;
        copy_transition_state();
        apply_next_view();
        return;
    case 4:
        transition_pending = true;
        transition = PlayViewTransition::fade_in;
        transition_progress = 0;
        apply_next_view();
        return;
    case 5:
        transition_pending = true;
        transition = PlayViewTransition::fade;
        copy_transition_state();
        switch_pending = true;
        return;
    case 7:
        transition_pending = true;
        transition = PlayViewTransition::hold;
        copy_transition_state();
        apply_next_view();
        return;
    default:
        transition = PlayViewTransition::none;
        apply_next_view();
        return;
    }
}

void PlayViewController::apply_next_view() {
    auto was_walk_view = false;
    if (current_view != nullptr) {
        current_view->deactivate();
        was_walk_view = current_type == PlayViewType::walk;
    }
    char const* name = nullptr;
    auto named = false;
    auto ride_flag = false;
    switch (next_type) {
    case PlayViewType::fly:
        name = "Fly View";
        named = true;
        break;
    case PlayViewType::fly_by:
        name = "Fly-By View";
        named = true;
        ride_flag = true;
        break;
    case PlayViewType::walk:
        name = "Walk View";
        named = true;
        break;
    case PlayViewType::ride:
        name = "Ride View";
        named = true;
        ride_flag = true;
        break;
    case PlayViewType::target:
        name = "Target View";
        named = true;
        break;
    case PlayViewType::pursuit:
        name = "Pursuit View";
        named = true;
        break;
    case PlayViewType::external_ride:
        name = "External Ride View";
        named = true;
        ride_flag = true;
        break;
    default:
        break;
    }
    ride_view = ride_flag;
    ride_camera = ride_flag;
    current_view = std::exchange(next_view, nullptr);
    if (auto* const views = play_views_instance(); views != nullptr) {
        views->on_view_type_changed(current_type, next_type);
    }
    current_type = next_type;
    next_type = PlayViewType::none;
    if (current_view != nullptr) {
        current_view->activate(was_walk_view);
    }
    auto* const queue = MainCommandQueue::instance();
    if (named && queue != nullptr && !attraction_mode() && Play::instance() != nullptr) {
        queue->post_message(name);
    }
}

void PlayViewController::update(float time_step, std::int32_t sub_step_index, std::int32_t sub_step_count, bool ignore_input) {
    constexpr auto FADE_SLOPE = -3.4999998f;
    if (current_view != nullptr) {
        current_view->update(time_step, sub_step_index, sub_step_count, ignore_input);
    }
    auto const clamped = [](float value) { return value > 0 ? std::fmin(value, 1.0f) : 0.0f; };
    auto const finish_transition = [&] {
        transition = PlayViewTransition::none;
        transition_progress = 0;
        limit_frame_scalar(1.0f);
    };
    switch (transition) {
    case PlayViewTransition::blend:
    case PlayViewTransition::hold:
    case PlayViewTransition::fade:
    case PlayViewTransition::fade_in:
        break;
    default:
        limit_frame_scalar(1.0f);
        return;
    }
    if (transition_pending) {
        if (sub_step_count - 1 == sub_step_index) {
            transition_pending = false;
        }
        limit_frame_scalar(1.0f);
        return;
    }
    switch (transition) {
    case PlayViewTransition::blend: {
        auto const step = time_step * 0.5f;
        transition_progress = step + transition_progress;
        if (transition_progress < 1.0f) {
            limit_frame_scalar(1.0f);
            return;
        }
        finish_transition();
        return;
    }
    case PlayViewTransition::hold:
        finish_transition();
        return;
    case PlayViewTransition::fade: {
        transition_progress = time_step * 0.35714287f + transition_progress;
        if (!(transition_progress < 0.5f) && switch_pending) {
            apply_next_view();
            switch_pending = false;
        }
        auto const progress = transition_progress;
        if (progress >= 1.0f) {
            finish_transition();
            return;
        }
        if (!(progress > 0 && progress < 1.0f)) {
            limit_frame_scalar(1.0f);
            return;
        }
        auto const rise = clamped((1.0f - progress) * FADE_SLOPE + 1.0f);
        auto const early = progress < 0.71428573f ? 0.0f : rise;
        auto const fall = clamped(progress * FADE_SLOPE + 1.0f);
        auto const weight = !(progress <= 0.2857143f) ? early : fall;
        limit_frame_scalar(weight * weight);
        return;
    }
    default: {
        transition_progress = time_step * 1.25f + transition_progress;
        auto const progress = transition_progress;
        if (progress >= 1.0f) {
            finish_transition();
            return;
        }
        auto const weight = clamped(progress);
        limit_frame_scalar(weight * weight);
        return;
    }
    }
}

bool PlayViewController::attaches_to_ride() const {
    return current_view != nullptr && current_view->attaches_to_ride;
}

bool PlayViewController::has_zoom() const {
    return current_view != nullptr && current_view->has_zoom;
}

float PlayViewController::field_of_view() const {
    if (current_view == nullptr) {
        return 0;
    }
    return current_view->field_of_view();
}

float PlayViewController::zoom() const {
    if (current_view == nullptr) {
        return 1;
    }
    return current_view->zoom();
}

bool PlayViewController::position_and_angles(engine::Vector3<float>& position, float& pitch, float& yaw) const {
    if (current_view == nullptr) {
        return false;
    }
    return current_view->position_and_angles(position, pitch, yaw);
}

void PlayViewController::compute_camera() {
    if (current_view != nullptr && current_view->has_camera()) {
        current_view->camera(view_matrix, view_valid, view_position);
    }
    if (transition != PlayViewTransition::blend && transition != PlayViewTransition::hold) {
        camera_matrix = view_matrix;
        camera_position = view_position;
        camera_valid = view_valid;
        engine::PerspectiveShadowMapManager::ride_camera_weight = ride_camera ? 1.0f : 0.0f;
        return;
    }
    auto progress = transition_progress;
    auto cube = progress * (progress * progress);
    auto smooth = cube * (progress * (progress * 6.0f + -15.0f) + 10.0f);
    engine::GraphTools::slerp_frames(camera_matrix, transition_matrix, view_matrix, smooth);
    auto remaining = 1.0f - smooth;
    camera_position = transition_position * remaining + view_position * smooth;
    camera_valid = transition_valid && view_valid;
    auto from_weight = transition_from_ride_camera ? 1.0f : 0.0f;
    auto to_weight = smooth * (ride_camera ? 1.0f : 0.0f);
    engine::PerspectiveShadowMapManager::ride_camera_weight = from_weight * remaining + to_weight;
}

void PlayViewController::set_target(engine::Vector3<float> const& target) {
    if (current_view == nullptr) {
        return;
    }
    current_view->set_target(target);
}

bool PlayViewController::move(float time_step, bool enabled) {
    if (current_view == nullptr) {
        return false;
    }
    return current_view->move(time_step, enabled);
}

bool PlayViewController::attach(void const* ride_object) {
    if (current_view == nullptr) {
        return false;
    }
    return current_view->attach(ride_object);
}

void PlayViewController::rotate(float yaw_delta, float pitch_delta) {
    if (current_view == nullptr) {
        return;
    }
    current_view->rotate(yaw_delta, pitch_delta);
}

void PlayViewController::place_camera(engine::Vector3<float> const* position, engine::Vector3<float> const* direction, engine::Vector3<float> const*) {
    if (current_view == nullptr) {
        return;
    }
    current_view->look(*position, *direction);
}
}
