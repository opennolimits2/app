#include "nolimits/track_view.hpp"

#include "engine/renderer.hpp"
#include "engine/sound_layer_impl.hpp"
#include "nolimits/play.hpp"
#include "nolimits/user_interface.hpp"

namespace nolimits {
void TrackView::set_matrix(engine::Matrix4x3rm<float> const& new_matrix) {
    matrix = new_matrix;
}

void TrackView::reset_pitch() {
    pitch = 0;
}

void TrackView::camera(engine::Matrix4x3rm<float>& camera_matrix, bool& valid, engine::Vector3<float>& camera_position) const {
    camera_matrix = matrix;
    camera_matrix.rotate_locally_around_y(-yaw);
    camera_matrix.rotate_locally_around_x(-pitch);
    valid = true;
    camera_position = matrix.translation();
}

TrackView::TrackView() {
    matrix = engine::Matrix4x3rm<float>::identity();
    pitch = 0;
    yaw = 0;
    step_input_held = false;
}
}
