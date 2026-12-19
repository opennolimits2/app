#include "nolimits/ride_view.hpp"

#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"
#include "engine/sound_layer_impl.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/train.hpp"
#include "nolimits/user_interface.hpp"

#include <cmath>

namespace nolimits {
bool RideView::attach(void const* attached_object) {
    auto const* const ride = static_cast<Ride const*>(attached_object);
    listener_valid = false;
    ride_object = nullptr;
    auto const valid = ride->valid;
    if (!valid) {
        return false;
    }
    view_matrix = ride->view_matrix;
    eye_matrix = ride->camera_matrix;
    car_matrix = ride->car_frame;
    camera_valid = true;
    double velocity;
    if (!ride->train_velocity(&velocity)) {
        return true;
    }
    if (!(std::fabs(velocity) < 1.0)) {
        return true;
    }
    auto const* const train = ride->train();
    if (train == nullptr) {
        return true;
    }
    if (train->harness_position != 1.0f) {
        return true;
    }
    if (train->harness_motion == HarnessMotion::closing) {
        return true;
    }
    listener_valid = true;
    ride_object = ride;
    return true;
}

void RideView::reset() {
    auto const identity = engine::Matrix4x3rm<float>::identity();
    view_matrix = identity;
    eye_matrix = identity;
    car_matrix = identity;
    pitch = 0;
    yaw = 0;
    camera_valid = false;
    listener_valid = false;
    ride_object = nullptr;
}

void RideView::reset_pitch() {
    pitch = 0;
}

void RideView::activate(bool) {
    reset();
}

void RideView::deactivate() {
    reset();
}

bool RideView::has_camera() const {
    return camera_valid;
}

void RideView::camera(engine::Matrix4x3rm<float>& matrix, bool& valid, engine::Vector3<float>& camera_position) const {
    matrix = view_matrix;
    matrix.rotate_locally_around_y(-yaw);
    matrix.rotate_locally_around_x(-pitch);
    valid = true;
    camera_position = eye_matrix.translation();
}

RideView::RideView() {
    attaches_to_ride = true;
    ride_object = nullptr;
    view_matrix = engine::Matrix4x3rm<float>::identity();
    eye_matrix = engine::Matrix4x3rm<float>::identity();
    car_matrix = engine::Matrix4x3rm<float>::identity();
    pitch = 0;
    yaw = 0;
    camera_valid = false;
    listener_valid = false;
}
}
