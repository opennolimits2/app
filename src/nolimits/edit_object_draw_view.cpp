#include "nolimits/edit_object_draw_view.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/renderer.hpp"
#include "engine/standard_mesh.hpp"
#include "nolimits/edit_object_draw.hpp"
#include "nolimits/main_render_view.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace nolimits {
void EditObjectDrawView::ensure_view_projection() {
    if (!view_projection_computed) {
        view_projection = view_state.view_projection();
        view_projection_computed = true;
    }
}

void EditObjectDrawView::invert_view_projection() {
    inverse_view_projection_attempted = true;
    ensure_view_projection();
    inverse_view_projection_valid = engine::invert_matrix4x4_dispatched(view_projection, inverse_view_projection);
}

engine::StandardMesh* EditObjectDrawView::select_level_of_detail(EditObjectMeshEntry const* entry) const {
    auto* const group = entry->mesh.get();
    if (has_flag(view_state.flags, engine::ViewStateFlag::orthographic)) {
        auto const forced = group->forced_level;
        return (forced == -1 ? group->levels.data() : group->levels.data() + forced)->get();
    }
    auto const& camera = view_state.camera_position;
    auto const& rows = entry->frame.rows;
    auto const x = camera.x - rows[0][3];
    auto const y = camera.y - rows[1][3];
    auto const z = camera.z - rows[2][3];
    auto distance = y * y;
    distance = x * x + distance;
    distance = z * z + distance;
    auto const scaled = entry->level_of_detail_scale * distance;
    if (group->level_distances[0] >= scaled) {
        return group->levels[0].get();
    }
    if (group->level_distances[1] >= scaled) {
        return group->levels[1].get();
    }
    if (group->level_distances[2] >= scaled) {
        return group->levels[2].get();
    }
    return nullptr;
}

float EditObjectDrawView::edit_object_pixel_world_length(std::array<float, 3> const* position, std::int32_t pixels) {
    if (inverse_view_projection_attempted) {
        if (!inverse_view_projection_valid) {
            return 1.0f;
        }
    } else {
        invert_view_projection();
        if (!inverse_view_projection_valid) {
            return 1.0f;
        }
    }
    ensure_view_projection();
    engine::Vector4<float> const homogeneous = {.x = (*position)[0], .y = (*position)[1], .z = (*position)[2], .w = 1.0f};
    auto const projected = view_projection * homogeneous;
    auto projected_x = projected.x;
    auto projected_y = projected.y;
    auto projected_z = projected.z;
    auto projected_w = projected.w;
    if (projected_w != 0.0f) {
        projected_y = projected_y / projected_w;
        projected_z = projected_z / projected_w;
        projected_w = projected_w / projected_w;
        projected_x = projected_x / projected.w;
    }
    auto const shifted_x = projected_x + 1.0f;
    auto const half_width = static_cast<double>(viewport_width) * 0.5;
    auto const scaled = half_width * static_cast<double>(shifted_x);
    auto const upper_limit = static_cast<float>(static_cast<std::int32_t>(static_cast<std::uint32_t>(viewport_width) + static_cast<std::uint32_t>(pixels)));
    auto const lower_limit = static_cast<float>(pixels);
    auto const negated_limit = -lower_limit;
    auto const screen_x = static_cast<float>(scaled);
    auto const offset = screen_x > upper_limit ? negated_limit : lower_limit;
    auto const moved_x = offset + screen_x;
    auto const normalized_x = static_cast<double>(moved_x) / half_width;
    auto const moved_ndc_x = static_cast<float>(normalized_x) + -1.0f;
    if (!inverse_view_projection_attempted) {
        invert_view_projection();
    }
    engine::Vector4<float> const moved = {.x = moved_ndc_x, .y = projected_y, .z = projected_z, .w = projected_w};
    auto const unprojected = inverse_view_projection * moved;
    auto world_x = unprojected.x;
    auto world_y = unprojected.y;
    auto world_z = unprojected.z;
    if (unprojected.w != 0.0f) {
        world_x = world_x / unprojected.w;
        world_y = world_y / unprojected.w;
        world_z = world_z / unprojected.w;
    }
    auto const delta_x = world_x - (*position)[0];
    auto const delta_y = world_y - (*position)[1];
    auto const delta_z = world_z - (*position)[2];
    auto sum = delta_y * delta_y;
    sum = delta_x * delta_x + sum;
    sum = delta_z * delta_z + sum;
    return std::sqrt(sum);
}
}
