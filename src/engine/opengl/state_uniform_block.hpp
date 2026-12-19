#pragma once

#include "engine/dynamic_draw.hpp"
#include "engine/opengl/opengl_renderer.hpp"

#include <array>

namespace engine::opengl {
struct StateUniformBlock {
    Vector4<float> light_position;
    std::array<Vector4<float>, 4> proj;
    std::array<Vector4<float>, 4> view_proj;
    std::array<Vector4<float>, 4> view;
    std::array<Vector4<float>, 4> prev_frame_view_proj;
    std::array<Vector4<float>, 3> eye_to_world3;
    Vector4<float> clip_plane;
    Vector4<float> ndc_to_wincoord;
    Vector4<float> view_world_pos;
    std::array<Vector4<float>, 12> shadow_matrices;
    std::array<Vector4<float>, 3> shadow_consts;
    std::array<Vector4<float>, 4> shadow_hq_offsets;
    std::array<Vector4<float>, 32> user_global;

    static StateUniformBlock& instance();
};
}
