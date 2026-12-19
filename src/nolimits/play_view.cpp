#include "nolimits/play_view.hpp"

#include "engine/angle.hpp"
#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_fly_view.hpp"
#include "nolimits/external_ride_view.hpp"
#include "nolimits/fly_by_view.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play.hpp"
#include "nolimits/player_walk_view.hpp"
#include "nolimits/pursuit_view.hpp"
#include "nolimits/ride_view.hpp"
#include "nolimits/track_view.hpp"
#include "nolimits/user_interface.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <vector>

namespace nolimits {
namespace {
constexpr auto HALF_PI = std::numbers::pi_v<float> / 2;
constexpr auto ROTATION_PER_INPUT = 0.005f;
constexpr auto RIDE_MAXIMUM_YAW = 2.2439947f;
constexpr auto WALK_MAXIMUM_PITCH = 1.0995574f;

bool angles_locked() {
    return attraction_mode() || head_mounted_mode();
}

template <typename View>
void step_free_view(View& view, float time_step) {
    auto const& input = view_movement_input();
    if (input == engine::Vector3<float>{}) {
        return;
    }
    auto movement = input;
    if (fast_view_movement) {
        movement.x = movement.x + movement.x;
        movement.y = movement.y * 2.0f;
        movement.z = movement.z * 2.0f;
    } else if (slow_view_movement) {
        movement.x = movement.x * 0.5f;
        movement.y = movement.y * 0.5f;
        movement.z = movement.z * 0.5f;
    }
    engine::Matrix4x3rm<float> orientation;
    orientation.set_rotation_around_y(-view.yaw);
    orientation.rotate_locally_around_x(-view.pitch);
    if (auto* const display = engine::head_mounted_display()) {
        auto head = display->orientation();
        head.rows[0][3] = 0;
        head.rows[1][3] = 0;
        head.rows[2][3] = 0;
        head.transpose_rotation();
        orientation *= head;
    }
    auto const step = orientation.rotate_vector(movement);
    auto const scaled_x = step.x * time_step;
    auto const scaled_y = step.y * time_step;
    auto const scaled_z = step.z * time_step;
    view.offset.x = scaled_x + view.offset.x;
    view.offset.y = scaled_y + view.offset.y;
    view.offset.z = scaled_z + view.offset.z;
}

template <typename View>
void rotate_clamped_pitch(View& view, float yaw_delta, float pitch_delta) {
    view.pitch = static_cast<float>(engine::wrap_radians(static_cast<double>(pitch_delta * ROTATION_PER_INPUT + view.pitch), true));
    view.yaw = static_cast<float>(engine::wrap_radians(static_cast<double>(yaw_delta * ROTATION_PER_INPUT + view.yaw), true));
    view.pitch = engine::clamped(view.pitch, -HALF_PI, HALF_PI);
    if (angles_locked()) {
        view.pitch = 0;
        view.yaw = 0;
    }
}

template <typename View>
void rotate_ride_limited(View& view, float yaw_delta, float pitch_delta) {
    view.pitch = static_cast<float>(engine::wrap_radians(static_cast<double>(pitch_delta * ROTATION_PER_INPUT + view.pitch), true));
    auto new_yaw = static_cast<float>(engine::wrap_radians(static_cast<double>(yaw_delta * ROTATION_PER_INPUT + view.yaw), true));
    auto limited_pitch = engine::clamped(view.pitch, -1.0471976f, 1.4959965f);
    auto limited_yaw = engine::clamped(new_yaw, -RIDE_MAXIMUM_YAW, RIDE_MAXIMUM_YAW);
    if (angles_locked()) {
        limited_pitch = 0;
        limited_yaw = 0;
    }
    view.pitch = limited_pitch;
    view.yaw = limited_yaw;
}

template <typename View>
void offset_camera(View const& view, engine::Matrix4x3rm<float>& matrix, bool& valid, engine::Vector3<float>& camera_position) {
    matrix.translate_locally(view.offset.x, view.offset.y, view.offset.z);
    matrix.rotate_locally_around_y(-view.yaw);
    matrix.rotate_locally_around_x(-view.pitch);
    valid = true;
    camera_position = matrix.translation();
}

}

float PlayerWalkView::walk_pitch_limited(PlayerWalkMode mode, float pitch) {
    auto walking_pitch = engine::clamped(pitch, -WALK_MAXIMUM_PITCH, WALK_MAXIMUM_PITCH);
    auto flying_pitch = engine::clamped(pitch, -HALF_PI, HALF_PI);
    return mode != PlayerWalkMode::flying ? walking_pitch : flying_pitch;
}

void PlayView::rotate(float, float) {}

void PlayView::look(engine::Vector3<float> const&, engine::Vector3<float> const&) {}

bool PlayView::move(float, bool) {
    return false;
}

void PlayView::update(float, std::int32_t, std::int32_t, bool) {}

void PlayView::reset_pitch() {}

bool PlayView::has_camera() const {
    return true;
}

bool PlayView::position_and_angles(engine::Vector3<float>&, float&, float&) const {
    return false;
}

float PlayView::zoom() const {
    return 1;
}

float PlayView::field_of_view() const {
    return 1;
}

void PlayView::set_target(engine::Vector3<float> const&) {}

bool PlayView::attach(void const*) {
    return false;
}

void PlayView::activate(bool) {}

void PlayView::deactivate() {}

bool PlayView::exit_placement(ViewExitPlacement*) const {
    return false;
}

void FlyByView::update(float time_step, std::int32_t, std::int32_t, bool) {
    step_free_view(*this, time_step);
}

void PursuitView::update(float time_step, std::int32_t, std::int32_t, bool) {
    step_free_view(*this, time_step);
}

void EditorFlyView::set(engine::Vector3<float> const& new_position, float new_pitch, float new_yaw) {
    position = new_position;
    yaw = new_yaw;
    pitch = engine::clamped(new_pitch, -HALF_PI, HALF_PI);
    if (angles_locked()) {
        yaw = 0;
        pitch = 0;
    }
}

void EditorFlyView::rotate(float yaw_delta, float pitch_delta) {
    rotate_clamped_pitch(*this, yaw_delta, pitch_delta);
}

void EditorFlyView::look(engine::Vector3<float> const& new_position, engine::Vector3<float> const& direction) {
    position = new_position;
    auto heading = std::atan2(-direction.x, -direction.z);
    auto squared_x = direction.x * direction.x;
    auto squared_z = direction.z * direction.z;
    auto elevation = std::atan2(direction.y, std::sqrt(squared_x + squared_z));
    yaw = -heading;
    pitch = engine::clamped(-elevation, -HALF_PI, HALF_PI);
    if (angles_locked()) {
        yaw = 0;
        pitch = 0;
    }
}

void TrackView::rotate(float yaw_delta, float pitch_delta) {
    rotate_clamped_pitch(*this, yaw_delta, pitch_delta);
}

void RideView::rotate(float yaw_delta, float pitch_delta) {
    rotate_ride_limited(*this, yaw_delta, pitch_delta);
}

void FlyByView::rotate(float yaw_delta, float pitch_delta) {
    rotate_clamped_pitch(*this, yaw_delta, pitch_delta);
}

void FlyByView::camera(engine::Matrix4x3rm<float>& matrix, bool& valid, engine::Vector3<float>& camera_position) const {
    matrix = car_matrix;
    offset_camera(*this, matrix, valid, camera_position);
}

void PursuitView::rotate(float yaw_delta, float pitch_delta) {
    rotate_clamped_pitch(*this, yaw_delta, pitch_delta);
}

void PursuitView::camera(engine::Matrix4x3rm<float>& matrix, bool& valid, engine::Vector3<float>& camera_position) const {
    matrix = engine::Matrix4x3rm<float>::from_translation(car_matrix.translation());
    offset_camera(*this, matrix, valid, camera_position);
}

void NLExternalRideView::rotate(float yaw_delta, float pitch_delta) {
    if (camera_object != nullptr && camera_object->clamp_angles_enabled) {
        rotate_ride_limited(*this, yaw_delta, pitch_delta);
        return;
    }
    rotate_clamped_pitch(*this, yaw_delta, pitch_delta);
}

void PlayerWalkView::rotate(float yaw_delta, float pitch_delta) {
    auto turned_pitch = engine::wrap_radians(static_cast<double>(pitch_delta * -ROTATION_PER_INPUT + pitch), true);
    pitch = head_mounted_mode() && mode == PlayerWalkMode::walking ? 0.0f : walk_pitch_limited(mode, static_cast<float>(turned_pitch));
    yaw = static_cast<float>(engine::wrap_radians(static_cast<double>(yaw_delta * ROTATION_PER_INPUT + yaw), true));
}

namespace {
constexpr std::int32_t NO_TRACK_INDEX = -1;
constexpr float FULL_STEP_INPUT = 1.0f;

}

void NLCoaster::collect_connected_track_indices(std::int32_t start_index, std::vector<std::int32_t>* connected) const {
    connected->clear();
    if (start_index == NO_TRACK_INDEX) {
        return;
    }
    connected->push_back(start_index);
    auto forward = start_index;
    auto backward = start_index;
    do {
        if (forward != NO_TRACK_INDEX) {
            forward = next_track_index(forward);
            if (forward != NO_TRACK_INDEX) {
                if (contains_track_index(*connected, forward)) {
                    forward = NO_TRACK_INDEX;
                } else {
                    connected->push_back(forward);
                }
            }
        }
        if (backward != NO_TRACK_INDEX) {
            backward = previous_track_index(backward);
            if (backward != NO_TRACK_INDEX) {
                if (contains_track_index(*connected, backward)) {
                    backward = NO_TRACK_INDEX;
                } else {
                    connected->insert(connected->begin(), backward);
                }
            }
        }
    } while (forward != NO_TRACK_INDEX || backward != NO_TRACK_INDEX);
}

BaseTrack* NLCoaster::find_next_track_group(Track const* current, bool forward) const {
    auto const track_count = static_cast<std::int32_t>(tracks.size());
    std::vector<std::int32_t> connected;
    if (track_count == 0) {
        return nullptr;
    }
    if (track_count == 1) {
        return checked_track(0).base_track;
    }
    auto index = find_track_index(current);
    if (index == NO_TRACK_INDEX) {
        return checked_track(0).base_track;
    }
    collect_connected_track_indices(index, &connected);
    auto const direction = forward ? 1 : -1;
    for (std::int32_t attempt = 0; attempt != track_count; ++attempt) {
        auto candidate = index + direction;
        candidate = candidate < track_count ? candidate : 0;
        index = candidate < 0 ? track_count - 1 : candidate;
        if (index < 0 || index >= track_count) {
            return nullptr;
        }
        if (contains_track_index(connected, index)) {
            continue;
        }
        auto previous = previous_track_index(index);
        if (previous != NO_TRACK_INDEX) {
            if (static_cast<std::int32_t>(tracks.size()) < 1) {
                continue;
            }
            if (previous != index) {
                auto minimum = index;
                auto closes_loop = false;
                while (previous != NO_TRACK_INDEX) {
                    auto const before = previous_track_index(previous);
                    minimum = previous < minimum ? previous : minimum;
                    previous = before;
                    if (previous == index) {
                        closes_loop = true;
                        break;
                    }
                }
                if (!closes_loop) {
                    continue;
                }
                if (minimum != index) {
                    continue;
                }
            }
        }
        auto cursor = static_cast<std::int64_t>(index);
        auto found_custom_track = false;
        while (true) {
            Track const track = checked_track(static_cast<std::size_t>(cursor));
            if (track.custom_track() != nullptr) {
                found_custom_track = true;
                break;
            }
            auto const next = next_track_index(static_cast<std::int32_t>(cursor));
            if (next == NO_TRACK_INDEX) {
                break;
            }
            cursor = next;
        }
        if (!found_custom_track) {
            continue;
        }
        auto const* const custom_track = checked_track(static_cast<std::size_t>(index)).custom_track();
        if (custom_track != nullptr && static_cast<std::uint32_t>(custom_track->vertices.size()) == 0) {
            continue;
        }
        return checked_track(static_cast<std::size_t>(index)).base_track;
    }
    return nullptr;
}

bool TrackView::move(float time_step, bool) {
    auto* const editor = editor_instance.get();
    if (editor == nullptr) {
        return false;
    }
    auto const& input = view_movement_input();
    auto previous_group = input.x <= -FULL_STEP_INPUT;
    auto next_group = input.x >= FULL_STEP_INPUT;
    auto const inside_dead_zone = !(input.x >= FULL_STEP_INPUT) && !(input.x <= -FULL_STEP_INPUT);
    if (inside_dead_zone) {
        step_input_held = false;
        previous_group = false;
        next_group = false;
    } else if (step_input_held) {
        previous_group = false;
        next_group = false;
    } else {
        step_input_held = true;
    }
    auto const jumps_within_track = alternate_view_movement;
    auto const forward_input = input.z;
    if (time_step != 0.0f && forward_input != 0.0f) {
        auto const fast = fast_view_movement;
        auto const slow = slow_view_movement;
        auto coaster = editor->retain_coaster();
        if (coaster.get() != nullptr) {
            auto const scaled = static_cast<double>(forward_input * -10.0f);
            auto const halved = scaled * 0.5;
            auto const slowed = slow ? halved : scaled;
            auto const boosted = scaled * 2.5;
            auto const speed = fast ? boosted : slowed;
            coaster->move_position(speed * static_cast<double>(time_step), track_position, TrackTrace::center, false, nullptr);
        }
    }
    auto changed = previous_group || next_group;
    if (changed && editor_instance != nullptr) {
        auto coaster = editor_instance->retain_coaster();
        if (coaster.get() == nullptr) {
            changed = true;
        } else if (static_cast<std::int32_t>(coaster->tracks.size()) < 1) {
            track_position.track.base_track = nullptr;
            changed = true;
        } else {
            auto* const track_slot = &track_position.track;
            auto* const step_slot = &track_position.step_coord;
            auto switch_track = !jumps_within_track;
            if (jumps_within_track) {
                if (track_slot->base_track == nullptr) {
                    switch_track = true;
                } else if (coaster->find_track_index(track_slot) == NO_TRACK_INDEX) {
                    changed = false;
                } else {
                    *step_slot = next_group ? track_slot->upper_step_coord() : StepCoord{};
                    changed = true;
                }
            } else if (track_slot->base_track != nullptr) {
                track_slot->remember_step_coord(*step_slot);
            }
            if (switch_track) {
                *step_slot = StepCoord{};
                auto* const next_track = coaster->find_next_track_group(track_slot, next_group);
                track_slot->base_track = next_track;
                if (next_track != nullptr) {
                    *step_slot = track_slot->remembered_step_coord();
                }
                changed = true;
            }
        }
    }
    return forward_input != 0.0f || changed;
}

PlayView::~PlayView() = default;
}
