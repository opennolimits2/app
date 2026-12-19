#include "nolimits/final_render_projected_decal_moving_object.hpp"

#include "engine/game_object.hpp"
#include "engine/view_state.hpp"
#include "nolimits/main.hpp"

#include <utility>

namespace nolimits {
namespace {
constexpr engine::GameObjectFlag no_construction_flags{};
}

FinalRenderProjectedDecalMovingObject::FinalRenderProjectedDecalMovingObject(ProjectedDecal projected_decal, bool renders_diffuse_decal,
                                                                             float maximum_distance)
    : MovingObject(&no_construction_flags, nullptr, nullptr),
      decal_bounding_box{.center = projected_decal.box.center,
                         .half_extents = projected_decal.box.half_extents,
                         .axes = {engine::Vector3<float>{.x = 1.0f, .y = 0.0f, .z = 0.0f}, engine::Vector3<float>{.x = 0.0f, .y = 1.0f, .z = 0.0f},
                                  engine::Vector3<float>{.x = 0.0f, .y = 0.0f, .z = 1.0f}}},
      decal(std::move(projected_decal)),
      diffuse_decal_mode(renders_diffuse_decal),
      squared_maximum_distance(maximum_distance * maximum_distance) {
    set_flags(flags | engine::GameObjectFlag::unaffected_by_lights);
    flags = (flags & ~engine::bounds_state_flags) | engine::GameObjectFlag::renderable | engine::GameObjectFlag::world_changed;
    local_bounding_box = decal_bounding_box;
    update_hierarchy(false, false, 0);
}

FinalRenderProjectedDecalMovingObject::~FinalRenderProjectedDecalMovingObject() = default;

std::int32_t FinalRenderProjectedDecalMovingObject::select_level_of_detail(engine::ViewState const& view) const {
    if (view.pass_type == engine::ViewPassType::shadow) {
        return -1;
    }
    return view.level_of_detail_distance(bounding_box.center) > squared_maximum_distance ? -1 : 0;
}

void FinalRenderProjectedDecalMovingObject::render(engine::ViewState const*, std::int32_t) {
    auto* const main = Main::instance();
    if (main == nullptr || !diffuse_decal_mode) {
        return;
    }
    main->add_projected_decal(decal, world);
}

void FinalRenderProjectedDecalMovingObject::compute_local_bounding_box(engine::OrientedBoundingBox* result) const {
    *result = decal_bounding_box.transformed(world);
}

void FinalRenderProjectedDecalMovingObject::set_local_frame(engine::Matrix4x3rm<float> const* matrix) {
    MovingObject::set_local_frame(matrix);
    flags |= engine::bounds_state_flags;
}
}
