#pragma once

#include "engine/vector.hpp"

#include <array>

namespace engine::vulkan {

struct VulkanStateBlock {
    Vector4<float> light_position;
    std::array<Vector4<float>, 4> projection;
    std::array<Vector4<float>, 4> view_projection;
    std::array<Vector4<float>, 4> view;
    std::array<Vector4<float>, 4> previous_frame_view_projection;
    std::array<Vector4<float>, 3> eye_to_world;
    Vector4<float> clip_plane;
    Vector4<float> ndc_to_window_coordinates;
    Vector4<float> view_world_position;
    std::array<Vector4<float>, 12> shadow_matrices;
    std::array<Vector4<float>, 3> shadow_consts;
    std::array<Vector4<float>, 4> shadow_hq_offsets;
    std::array<Vector4<float>, 32> user_global;
};

}
