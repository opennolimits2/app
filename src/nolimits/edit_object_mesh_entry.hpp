#pragma once

#include "engine/frustum.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/view_state.hpp"
#include "nolimits/edit_object_draw_view.hpp"
#include "nolimits/edit_object_level_of_detail_mesh.hpp"
#include "nolimits/edit_object_pick_block.hpp"

#include <cstdint>

namespace nolimits {
struct EditObjectMeshEntry {
    std::uint32_t render_layers = 0;
    std::uint32_t variant_mask = 0;
    std::int32_t draw_state_index = 0;
    engine::IntrusivePointer<EditObjectLevelOfDetailMesh> mesh;
    engine::Matrix4x3rm<float> frame;
    engine::AxisAlignedBoundingBox bounds;
    engine::AxisAlignedBoundingBox blend_bounds;
    float level_of_detail_scale = 0;
    EditObjectPickBlock pick;

    engine::StandardMesh* pick_level_of_detail(engine::ViewState const* view_state) const;
};
}
