#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <cstddef>

namespace engine::GraphTools {
struct GetVertexPosAt {
    virtual ~GetVertexPosAt() = default;
    virtual Vector3<float> vertex_position_at(std::size_t index) const = 0;
};
}
