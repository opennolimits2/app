#include "nolimits/tunnel_render_object.hpp"

#include "engine/game_object.hpp"

#include <cstdint>

namespace nolimits {

TunnelRenderObject::TunnelRenderObject() : engine::RenderObject(engine::GameObjectFlag{}) {}

TunnelRenderObject::~TunnelRenderObject() = default;

void TunnelRenderObject::on_inserted_into_octree(engine::Octree* octree) {
    engine::GameObject::on_inserted_into_octree(octree);
    occluder_meshes.register_object(this);
}

void TunnelRenderObject::on_removed_from_octree(engine::Octree* octree) {
    occluder_meshes.unregister_object(this);
    engine::GameObject::on_removed_from_octree(octree);
}

void TunnelRenderObject::build_occluder_meshes(engine::Model const* model) {
    occluder_meshes.build_from_model(model);
    std::int32_t const value = 0x80000;
    occluder_meshes.set_view_mask(value);
}
}
