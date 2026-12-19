#pragma once

#include "engine/game_object.hpp"
#include "engine/model.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "nolimits/final_render_object_create_element_interface.hpp"

namespace nolimits {
struct FinalRenderInstancedModel {
    engine::IntrusivePointer<engine::MeshBase> mesh;
    engine::OrientedBoundingBox bounding_box;

    void build(engine::JobState* context, FinalRenderObjectCreateElementInterface* elements);
};
}
