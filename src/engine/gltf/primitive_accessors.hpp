#pragma once

#include "engine/gltf/gltf_vertex.hpp"
#include "engine/gltf/value_accessor.hpp"

#include <cstddef>
#include <cstdint>

namespace engine::gltf {
struct PrimitiveAccessors {
    ValueAccessor position;
    ValueAccessor normal;
    ValueAccessor texcoord_0;
    ValueAccessor texcoord_1;
    ValueAccessor color_0;
    ValueAccessor color_1;
    ValueAccessor joints_0;
    ValueAccessor weights_0;

    void decode_vertex(std::uint32_t index, GltfVertex& vertex);
};
}
