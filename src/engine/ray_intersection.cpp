#include "engine/ray_intersection.hpp"

#include "engine/game_object.hpp"
#include "engine/octree.hpp"
#include "engine/ref_object.hpp"
#include "engine/shadow_manager.hpp"

#include <cstdint>

namespace engine {
namespace {
constexpr std::uint32_t UNSET_LAYER_MASK = 0xffffffff;
constexpr auto UNSET_INDEX = -1;
}

GameObject const* RayIntersection::topmost_object() const {
    auto const* object = static_cast<GameObject const*>(second_object.get());
    if (object == nullptr) {
        return nullptr;
    }
    while (object->parent_object != nullptr) {
        object = object->parent_object;
    }
    return object;
}

void RayIntersection::reset(float maximum_distance) {
    distance = maximum_distance;
    hit_position = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    hit_plane = {.normal = {.x = 0.0f, .y = 0.0f, .z = 0.0f}, .offset = 0.0f};
    second_object.reset();
    first_object.reset();
    hit_index = UNSET_INDEX;
    hit_world.rows = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}}};
}

RayIntersection::RayIntersection(float maximum_distance) {
    layer_mask = UNSET_LAYER_MASK;
    variant_mask = UNSET_LAYER_MASK;
    trace_flags = SceneQueryMode{};
    distance = maximum_distance;
    hit_position = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    hit_plane = {.normal = {.x = 0.0f, .y = 0.0f, .z = 0.0f}, .offset = 0.0f};
    hit_world.rows = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}}};
    hit_index = UNSET_INDEX;
}

void RayIntersection::set_hit_objects(RefObject* first, RefObject* second) {
    if (first != first_object.get()) {
        first_object = IntrusivePointer<RefObject>::retained(first);
    }
    if (second != second_object.get()) {
        second_object = IntrusivePointer<RefObject>::retained(second);
    }
}

bool intersect_scene(RayIntersection* intersection, Ray const* ray) {
    return scene_octree()->root->intersect_ray(intersection, ray);
}
}
