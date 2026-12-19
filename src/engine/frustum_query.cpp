#include "engine/frustum_query.hpp"

#include "engine/engine.hpp"
#include "engine/game_object.hpp"
#include "engine/obb_intersection_object.hpp"
#include "engine/octree.hpp"
#include "engine/shadow_manager.hpp"

#include <cfloat>
#include <cstdint>

namespace engine {

FrustumQuery::FrustumQuery()
    : distance(0.0),
      index(-1),
      object(nullptr),
      position{.x = 0.0f, .y = 0.0f, .z = 0.0f},
      depth(FLT_MAX),
      hits_pick_object(false),
      has_hit(false),
      layer_mask(0xffffffffU),
      variant_mask(0xffffffffU),
      origin{.x = 0.0f, .y = 0.0f, .z = 0.0f},
      direction{.x = 0.0f, .y = 0.0f, .z = 0.0f},
      view_state(nullptr) {
    frustum.reset();
}

void FrustumQuery::record_hit(RefObject* hit_object, std::int64_t hit_index, Vector3<float> const* hit_position, double hit_distance, float hit_depth,
                              bool picks_object) {
    has_hit = true;
    index = hit_index;
    object = hit_object;
    distance = hit_distance;
    position = *hit_position;
    depth = hit_depth;
    hits_pick_object = picks_object;
}

void visit_scene(IntersectionObject const* bounding_object, void* iterator) {
    scene_octree()->root->visit(bounding_object, false, iterator);
}

}
