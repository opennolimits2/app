#pragma once

#include "engine/frustum.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct IntersectionObject;
struct RefObject;
struct ViewState;

struct FrustumQuery {
    double distance;
    std::int64_t index;
    RefObject* object;
    Vector3<float> position;
    float depth;
    bool hits_pick_object;
    bool has_hit;
    std::uint32_t layer_mask;
    std::uint32_t variant_mask;
    Frustum frustum;
    Vector3<float> origin;
    Vector3<float> direction;
    ViewState const* view_state;

    FrustumQuery();
    void record_hit(RefObject* hit_object, std::int64_t hit_index, Vector3<float> const* hit_position, double hit_distance, float hit_depth,
                    bool picks_object);
};

void visit_scene(IntersectionObject const* bounding_object, void* iterator);
}
