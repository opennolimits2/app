#pragma once

#include "engine/head_mounted_pose.hpp"
#include "engine/matrix.hpp"
#include "engine/mirror_mode.hpp"
#include "engine/vector.hpp"
#include "engine/virtual_reality_device.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct VirtualRealityDevice;

struct EyeFrustum {
    Vector4<float> tangents;
    MirrorMode display_eye = MirrorMode::fit;
};

struct StereoParameters {
    std::array<EyeFrustum, 2> eye_frustums;
    float eye_offset = 0;
};

struct ViewSetupTiming {
    std::uint32_t milliseconds = 0;
    std::uint8_t sample_index = 0;
    std::uint8_t sample_identifier = 0;
};

struct HeadMountedFrame {
    VirtualRealityFrameFlag frame = {};
    HeadMountedPose first_pose{};
    HeadMountedPose second_pose{};
};

struct StereoViewSetup {
    Matrix4x3rm<float> gui_transform;
    Matrix4x3rm<float> camera;
    Matrix4x3rm<float> head_view;
    Matrix4x3rm<float> head_camera;
    std::array<Matrix4x3rm<float>, 2> eye_views;
    Vector3<float> head_position;
    float field_of_view = 0;
    float zoom = 0;
    std::array<HeadMountedPose, 2> head_mounted_poses{};
    VirtualRealityFrameFlag head_mounted_frame = {};
    std::array<EyeFrustum, 2> eye_frustums;
    float eye_offset = 0;
    bool stereo = false;
    bool riding = false;
    std::uint8_t head_view_properties = 0;
    bool custom_field_of_view = false;
    bool head_view_active = false;
    std::uint8_t sample_index = 0;
    std::uint8_t sample_identifier = 0;

    void set(std::uint8_t view_properties, Matrix4x3rm<float> const* view, StereoParameters const* parameters, VirtualRealityDevice* display,
             bool view_riding, bool view_custom_field_of_view, float view_field_of_view, float view_zoom, ViewSetupTiming const* timing);
    void initialize_play_camera();
};
}
