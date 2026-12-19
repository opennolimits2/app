#include "nolimits/final_render_steel_catwalk_static.hpp"

#include "engine/game_object.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"

namespace nolimits {
FinalRenderSteelCatwalkStatic::FinalRenderSteelCatwalkStatic() = default;

FinalRenderSteelCatwalkStatic::~FinalRenderSteelCatwalkStatic() = default;

void FinalRenderSteelCatwalkStatic::on_inserted_into_octree(engine::Octree* octree) {
    GameObject::on_inserted_into_octree(octree);
    if (!occluder_mesh_list.meshes.empty()) {
        occluder_mesh_list.register_object(this);
    }
}

void FinalRenderSteelCatwalkStatic::on_removed_from_octree(engine::Octree* octree) {
    GameObject::on_removed_from_octree(octree);
    if (!occluder_mesh_list.meshes.empty()) {
        occluder_mesh_list.unregister_object(this);
    }
}
}
