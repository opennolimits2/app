#pragma once

#include "engine/game_object.hpp"

namespace engine {

struct DynamicDraw;
struct LightEntity;

struct LightGameObject : GameObject {
    LightGameObject();
    ~LightGameObject() override;
    void draw_bounding_box(DynamicDraw* draw, DebugDrawFlag const* mode) override;

    IntrusivePointer<LightEntity> light;
};

}
