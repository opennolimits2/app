#include "nolimits/final_render_static_game_object.hpp"

#include "nolimits/final_render_instanced_model.hpp"
#include "nolimits/final_render_static_object.hpp"
#include "nolimits/track_style.hpp"

namespace nolimits {
FinalRenderStaticGameObject::FinalRenderStaticGameObject() : GameObject(engine::GameObjectFlag{}) {
}

void FinalRenderStaticGameObject::apply_instanced_model(engine::JobState* context, FinalRenderObjectCreateElementInterface* elements) {
    FinalRenderInstancedModel model;
    model.build(context, elements);
    auto* const mesh = model.mesh.get();
    if (mesh == nullptr) {
        return;
    }
    set_mesh(mesh);
    flags = (flags & ~engine::bounds_state_flags) | engine::GameObjectFlag::renderable | engine::GameObjectFlag::world_changed;
    local_bounding_box = model.bounding_box;
    update_hierarchy(true, false, 0);
}
}
