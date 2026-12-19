#include "nolimits/external_ride_view.hpp"

#include "engine/renderer.hpp"
#include "engine/sound_layer_impl.hpp"
#include "nolimits/external_ride_camera.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_lifecycle.hpp"
#include "nolimits/user_interface.hpp"

namespace nolimits {
void NLExternalRideView::activate(bool from_walk_view) {
    if (camera_object != nullptr) {
        camera_object->walk_mode = from_walk_view;
        camera_object->view_active = true;
    }
    pitch = 0;
    yaw = 0;
}

void NLExternalRideView::deactivate() {
    if (camera_object == nullptr) {
        return;
    }
    camera_object->view_active = false;
    camera_object->view_transition_pending = false;
    camera_object.reset();
}

void NLExternalRideView::reset_pitch() {
    pitch = 0;
}

bool NLExternalRideView::has_camera() const {
    return camera_object != nullptr && camera_object->active;
}

bool NLExternalRideView::has_pending_view_transition() const {
    return camera_object != nullptr && camera_object->view_transition_pending;
}

void NLExternalRideView::camera(engine::Matrix4x3rm<float>& matrix, bool& valid, engine::Vector3<float>& camera_position) const {
    if (camera_object == nullptr || !camera_object->active) {
        matrix = engine::Matrix4x3rm<float>::identity();
        camera_position = {};
        valid = true;
        return;
    }
    matrix = camera_object->matrix;
    matrix.rotate_locally_around_y(-yaw);
    matrix.rotate_locally_around_x(-pitch);
    camera_position = matrix.translation();
    clamp_to_camera_bounds(camera_position);
    matrix.rows[0][3] = camera_position.x;
    matrix.rows[1][3] = camera_position.y;
    matrix.rows[2][3] = camera_position.z;
    valid = true;
}

NLExternalRideView::NLExternalRideView() {
    pitch = 0;
    yaw = 0;
}

NLExternalRideView::~NLExternalRideView() {
    if (camera_object != nullptr) {
        camera_object->view_active = false;
        camera_object->view_transition_pending = false;
        camera_object->active = false;
    }
}

void NLExternalRideView::release_camera() {
    if (camera_object == nullptr) {
        return;
    }
    camera_object->view_active = false;
    camera_object->view_transition_pending = false;
    camera_object->active = false;
    camera_object.reset();
}

void NLExternalRideView::set_camera(ExternalRideCamera* camera) {
    if (camera_object.get() == camera) {
        return;
    }
    camera_object = engine::IntrusivePointer<ExternalRideCamera>::retained(camera);
}
}
