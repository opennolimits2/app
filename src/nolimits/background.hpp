#pragma once

#include "engine/oriented_bounding_box.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/environment_background_layer.hpp"
#include "nolimits/environment_river.hpp"
#include "nolimits/environment.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {

struct Bitmap;
struct GameObject;
struct JobState;
struct Model;
struct Ray;
struct RefObject;
struct StandardMesh;
struct ViewState;
template <typename Object>
class IntrusivePointer;

}

namespace nolimits {

struct BackgroundHeightGridScope;
struct BackgroundLayerBitmaps;
struct LayerStack;
struct LayerVectors;
struct Terrain;
struct Settings;
struct TerrainLayerValues;

float background_blend_factor(float half_size, float radius, float x, float z);

struct BackgroundEntry {
    engine::IntrusivePointer<engine::RefObject> object;
    engine::OrientedBoundingBox bounds;
};

struct Background {
    std::vector<BackgroundEntry> entries;
    engine::IntrusivePointer<engine::RefObject> source_object;

    explicit Background(engine::RefObject* new_source_object);
    Background(Background const&) = delete;
    Background& operator=(Background const&) = delete;
    void collect_entries(engine::GameObject* object);
    bool trace(std::int32_t mask, engine::Ray const* ray) const;
    void render(engine::ViewState* view_state);
};

struct BackgroundRiverPoint {
    engine::Vector2<float> position;
    float width = 0;
};

struct BackgroundRiver {
    std::vector<BackgroundRiverPoint> points;
    float depth_factor = 0;
};

}
