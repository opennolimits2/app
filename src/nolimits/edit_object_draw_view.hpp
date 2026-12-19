#pragma once

#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/view_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

struct StandardFace;
struct StandardMesh;

}

namespace nolimits {
struct EditObjectLitVertex;
struct EditObjectMeshEntry;

struct EditObjectDrawView {
    engine::ViewState view_state;
    engine::Matrix4x4<float> view_projection;
    engine::Matrix4x4<float> inverse_view_projection;
    engine::Matrix4x3rm<float> normal_matrix;
    std::uint32_t render_layer_filter = 0;
    std::uint32_t variant_filter = 0;
    std::int32_t viewport_width = 0;
    std::int32_t viewport_height = 0;
    bool orthographic = false;
    bool view_projection_computed = false;
    bool inverse_view_projection_attempted = false;
    bool inverse_view_projection_valid = false;
    bool normal_matrix_computed = false;

    void ensure_view_projection();
    void invert_view_projection();
    engine::StandardMesh* select_level_of_detail(EditObjectMeshEntry const* entry) const;
    bool group_faces_away(EditObjectLitVertex const* buffer, engine::StandardFace const* record);
    float edit_object_pixel_world_length(std::array<float, 3> const* position, std::int32_t pixels);
};

}
