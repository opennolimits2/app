#include "nolimits/final_render_steel_catwalk_moveable.hpp"

#include "engine/game_object.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"

namespace nolimits {
FinalRenderSteelCatwalkMoveable::FinalRenderSteelCatwalkMoveable() = default;

FinalRenderSteelCatwalkMoveable::~FinalRenderSteelCatwalkMoveable() = default;

void FinalRenderSteelCatwalkMoveable::on_inserted_into_octree(engine::Octree* octree) {
    GameObject::on_inserted_into_octree(octree);
    if (!occluder_mesh_list.meshes.empty()) {
        occluder_mesh_list.register_object(this);
    }
}

void FinalRenderSteelCatwalkMoveable::on_removed_from_octree(engine::Octree* octree) {
    GameObject::on_removed_from_octree(octree);
    if (!occluder_mesh_list.meshes.empty()) {
        occluder_mesh_list.unregister_object(this);
    }
}
}
