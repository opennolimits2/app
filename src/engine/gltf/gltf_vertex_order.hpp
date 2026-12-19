#pragma once

#include "engine/gltf/gltf_vertex.hpp"

namespace engine::gltf {
struct GltfVertexOrder {
    bool operator()(GltfVertex const& left, GltfVertex const& right) const {
        return left.less(right);
    }
};
}
