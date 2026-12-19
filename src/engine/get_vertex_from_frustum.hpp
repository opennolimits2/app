#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/engine_option.hpp"
#include "engine/frustum.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/intersection_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"

#include <cstddef>

namespace engine {
struct GetVertexFromFrustum : GraphTools::GetVertexPosAt {
    explicit GetVertexFromFrustum(Frustum const* frustum) : frustum(frustum) {}

    Frustum const* frustum = nullptr;

    Vector3<float> vertex_position_at(std::size_t index) const override;
};
}
