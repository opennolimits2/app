#include "nolimits/final_render_moveable_object.hpp"

#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_instanced_model.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/track.hpp"

namespace nolimits {
namespace {
constexpr engine::GameObjectFlag no_construction_flags{};
}

FinalRenderMoveableObject::FinalRenderMoveableObject() : MovingObject(&no_construction_flags, nullptr, nullptr) {
}

FinalRenderMoveableObject::~FinalRenderMoveableObject() = default;

void FinalRenderMoveableObject::set_local_frame(engine::Matrix4x3rm<float> const* matrix) {
    MovingObject::set_local_frame(matrix);
    auto const transformed_box = model_bounding_box.transformed(*matrix);
    flags = (flags & ~engine::bounds_state_flags) | engine::GameObjectFlag::renderable | engine::GameObjectFlag::world_changed;
    local_bounding_box = transformed_box;
}

void FinalRenderMoveableObject::apply_instanced_model(FinalRenderInstancedModel const* model) {
    auto* const mesh = model->mesh.get();
    if (mesh == nullptr) {
        return;
    }
    set_mesh(mesh);
    flags = (flags & ~engine::bounds_state_flags) | engine::GameObjectFlag::renderable | engine::GameObjectFlag::world_changed;
    local_bounding_box = model->bounding_box;
    update_hierarchy(true, false, 0);
    model_bounding_box = model->bounding_box;
}

void FinalRenderMoveableObject::build_and_apply_instanced_model(engine::JobState* context, FinalRenderObjectCreateElementInterface* elements) {
    FinalRenderInstancedModel model;
    model.build(context, elements);
    apply_instanced_model(&model);
}
}
