#pragma once

#include "engine/matrix.hpp"
#include "engine/moving_object.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "nolimits/projected_decal.hpp"

#include <cstdint>

namespace engine {
struct ViewState;
}

namespace nolimits {
struct FinalRenderProjectedDecalMovingObject : engine::MovingObject {
    FinalRenderProjectedDecalMovingObject(ProjectedDecal projected_decal, bool renders_diffuse_decal, float maximum_distance);
    ~FinalRenderProjectedDecalMovingObject() override;
    std::int32_t select_level_of_detail(engine::ViewState const& view) const override;
    void render(engine::ViewState const* view, std::int32_t level_of_detail) override;
    void compute_local_bounding_box(engine::OrientedBoundingBox* result) const override;
    void set_local_frame(engine::Matrix4x3rm<float> const* matrix) override;

    engine::OrientedBoundingBox decal_bounding_box;
    ProjectedDecal decal;
    bool diffuse_decal_mode = false;
    float squared_maximum_distance = 0;
};
}
