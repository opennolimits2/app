#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <memory>

namespace engine {
struct Texture;
}

namespace nolimits {
struct ProjectedDecal {
    std::shared_ptr<engine::Texture> texture;
    engine::AxisAlignedBoundingBox box;
    engine::Vector2<float> uv_scale = {.x = 0.5f, .y = 0.5f};
    float alpha = 1.0f;
    bool debug_box = false;
};

struct ProjectedDecalInstance {
    ProjectedDecal decal;
    engine::Matrix4x3rm<float> world;
};
}
