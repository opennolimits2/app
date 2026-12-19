#include "engine/stereo_view_setup.hpp"

#include "engine/graph_tools.hpp"

#include <cstdint>

namespace engine {

void StereoViewSetup::set(std::uint8_t view_properties, Matrix4x3rm<float> const* view, StereoParameters const* parameters,
                          VirtualRealityDevice* display, bool view_riding, bool view_custom_field_of_view, float view_field_of_view,
                          float view_zoom, ViewSetupTiming const* timing) {
    sample_index = timing->sample_index;
    sample_identifier = timing->sample_identifier;
    head_view_active = false;
    riding = view_riding;
    custom_field_of_view = view_custom_field_of_view;
    field_of_view = view_field_of_view;
    gui_transform = *view;
    if (view_properties != 0) {
        camera = *view;
        auto source = *view;
        source.invert_similarity_into(camera);
    } else {
        Matrix4x3rm<float> inverse;
        view->invert_affine_into(inverse);
        camera = inverse;
    }
    head_view_properties = view_properties;
    auto head_properties = view_properties;
    if (parameters != nullptr) {
        stereo = true;
        eye_frustums = parameters->eye_frustums;
        eye_offset = parameters->eye_offset;
        if (display != nullptr) {
            display->eye_setup(eye_views.data(), nullptr);
            eye_views[0] *= *view;
            eye_views[1] *= *view;
            GraphTools::slerp_frames(head_view, eye_views[0], eye_views[1], 0.5f);
            head_view_active = true;
            head_properties = head_view_properties;
        } else {
            eye_views[0] = *view;
            eye_views[0].rows[0][3] = parameters->eye_offset + eye_views[0].rows[0][3];
            eye_views[0].rows[1][3] = eye_views[0].rows[1][3] + 0.0f;
            eye_views[0].rows[2][3] = eye_views[0].rows[2][3] + 0.0f;
            eye_views[1] = *view;
            eye_views[1].rows[0][3] = eye_views[1].rows[0][3] - parameters->eye_offset;
            eye_views[1].rows[1][3] = eye_views[1].rows[1][3] + 0.0f;
            eye_views[1].rows[2][3] = eye_views[1].rows[2][3] + 0.0f;
            head_view = *view;
        }
    } else {
        stereo = false;
        head_view = *view;
        eye_views[0] = *view;
        eye_views[1] = *view;
    }
    head_camera = head_view;
    auto head_source = head_view;
    if (head_properties != 0) {
        head_source.invert_similarity_into(head_camera);
    } else {
        head_source.invert_affine_into(head_camera);
    }
    head_position = {.x = head_camera.rows[0][3], .y = head_camera.rows[1][3], .z = head_camera.rows[2][3]};
    zoom = view_zoom;
    head_mounted_frame = {};
    if (display == nullptr) {
        return;
    }
    auto const frame = display->frame_at(timing->milliseconds);
    if (!frame) {
        return;
    }
    head_mounted_frame = frame->frame;
    head_mounted_poses = {frame->first_pose, frame->second_pose};
}

void StereoViewSetup::initialize_play_camera() {
    auto* const setup = this;
    auto const identity = engine::Matrix4x3rm<float>::identity();
    setup->gui_transform = identity;
    setup->camera = identity;
    setup->head_view = identity;
    setup->head_camera = identity;
    setup->eye_views = {identity, identity};
    setup->head_position = {};
    setup->field_of_view = 0;
    setup->zoom = 1.0f;
    setup->head_mounted_poses = {engine::HeadMountedPose{.matrix = identity}, engine::HeadMountedPose{.matrix = identity}};
    setup->head_mounted_frame = {};
    setup->eye_frustums = {};
    setup->eye_frustums[0].display_eye = engine::MirrorMode::left_eye;
    setup->eye_frustums[1].display_eye = engine::MirrorMode::right_eye;
    setup->eye_offset = 0.0325f;
    setup->stereo = false;
    setup->riding = false;
    setup->head_view_properties = 0;
    setup->custom_field_of_view = false;
    setup->head_view_active = false;
    setup->sample_index = 0xff;
    setup->sample_identifier = 0;
}

}
