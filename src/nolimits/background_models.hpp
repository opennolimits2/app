#pragma once

#include "engine/bitmap.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/terrain_layer_values.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
struct JobState;
struct Model;
struct StandardMesh;
struct Vertex;
struct RefObject;
}

namespace nolimits {
struct HeightGrid;
struct BackgroundGenerator;

struct BackgroundLayerBitmaps {
    engine::IntrusivePointer<engine::Bitmap> second_bitmap;
    engine::IntrusivePointer<engine::Bitmap> first_bitmap;
    float first_scale = 0;
    float second_scale = 0;
};

struct BackgroundHeightGridScope {
    BackgroundGenerator* generator = nullptr;
    std::unique_ptr<HeightGrid> grid;
};

engine::IntrusivePointer<engine::StandardMesh> reduce_background_mesh(void const* unused, engine::JobState* job, engine::StandardMesh* mesh,
                                                              std::int32_t target_triangle_count);
}
