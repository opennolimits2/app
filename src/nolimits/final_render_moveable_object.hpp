#pragma once

#include "engine/game_object.hpp"
#include "engine/matrix.hpp"
#include "engine/model.hpp"
#include "engine/moving_object.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "nolimits/final_render_instanced_model.hpp"
#include "nolimits/final_render_object_create_element_interface.hpp"

namespace nolimits {
struct FinalRenderMoveableObject : engine::MovingObject {
    FinalRenderMoveableObject();
    ~FinalRenderMoveableObject() override;
    void set_local_frame(engine::Matrix4x3rm<float> const* matrix) override;

    engine::OrientedBoundingBox model_bounding_box = {};

    void apply_instanced_model(FinalRenderInstancedModel const* model);
    void build_and_apply_instanced_model(engine::JobState* context, FinalRenderObjectCreateElementInterface* elements);
};
}
