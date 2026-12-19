#include "engine/light_game_object.hpp"

#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/frustum.hpp"
#include "engine/game_object.hpp"
#include "engine/light.hpp"
#include "engine/light_bounding_object.hpp"

namespace engine {
LightGameObject::LightGameObject() : GameObject(GameObjectFlag{}) {}

LightGameObject::~LightGameObject() = default;

void LightGameObject::draw_bounding_box(DynamicDraw* draw, DebugDrawFlag const* mode) {
    if (!has_flag(*mode, DebugDrawFlag::light_bounds)) {
        return;
    }
    auto* const owned_light = light.get();
    if (owned_light == nullptr) {
        return;
    }
    if (!owned_light->directional || !owned_light->casts_shadows) {
        return;
    }
    if (owned_light->color.x == 0 && owned_light->color.y == 0 && owned_light->color.z == 0) {
        return;
    }
    if (owned_light->first_bounds.has_frustum != 0) {
        draw->float_color = {.x = 1.0f, .y = 1.0f, .z = 0.0f, .w = 1.0f};
        draw->current_color_type = VertexColorFormat::floating_point;
        owned_light->first_bounds.frustum.draw_edges(draw);
    }
    if (owned_light->bounding_object.has_frustum != 0) {
        draw->float_color = {.x = 1.0f, .y = 0.5f, .z = 0.0f, .w = 1.0f};
        draw->current_color_type = VertexColorFormat::floating_point;
        owned_light->bounding_object.frustum.draw_edges(draw);
    }
}
}
