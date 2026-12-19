#include "nolimits/editor_fly_view.hpp"

#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"
#include "engine/sound_layer_impl.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/user_interface.hpp"

namespace nolimits {
namespace {
constexpr auto MAXIMUM_FLY_STEP_SPEED = 100.0f;
}

bool EditorFlyView::position_and_angles(engine::Vector3<float>& camera_position, float& camera_pitch, float& camera_yaw) const {
    camera_position = position;
    camera_pitch = pitch;
    camera_yaw = yaw;
    return true;
}

void EditorFlyView::camera(engine::Matrix4x3rm<float>& matrix, bool& valid, engine::Vector3<float>& camera_position) const {
    matrix = engine::Matrix4x3rm<float>::from_translation(position);
    matrix.rotate_locally_around_y(-yaw);
    matrix.rotate_locally_around_x(-pitch);
    valid = true;
    camera_position = position;
}

void EditorFlyView::reset_pitch() {
    pitch = 0;
}

bool EditorFlyView::move(float time_step, bool enabled) {
    if (!enabled) {
        return false;
    }
    auto const& input = view_movement_input();
    auto idle = input == engine::Vector3<float>{};
    if (time_step == 0 || idle) {
        return !idle;
    }
    auto speed = 20.0f;
    if (auto const* current_settings = settings()) {
        if (fast_view_movement) {
            speed = current_settings->fast_fly_speed;
        } else if (slow_view_movement) {
            speed = current_settings->slow_fly_speed;
        } else {
            speed = current_settings->fly_speed;
        }
    }
    auto step_z = engine::clamped(speed * input.z, -MAXIMUM_FLY_STEP_SPEED, MAXIMUM_FLY_STEP_SPEED);
    auto step_x = engine::clamped(input.x * speed, -MAXIMUM_FLY_STEP_SPEED, MAXIMUM_FLY_STEP_SPEED);
    auto step_y = engine::clamped(input.y * speed, -MAXIMUM_FLY_STEP_SPEED, MAXIMUM_FLY_STEP_SPEED);
    engine::Vector3<float> const step = {.x = step_x * time_step, .y = step_y * time_step, .z = step_z * time_step};
    engine::Matrix4x3rm<float> matrix;
    auto valid = false;
    engine::Vector3<float> camera_position;
    camera(matrix, valid, camera_position);
    position = matrix.rotate_vector(step) + position;
    clamp_to_view_bounds(position);
    return true;
}

EditorFlyView::EditorFlyView() {
    position = {};
    yaw = 0;
    pitch = 0;
}
}
