#include "engine/depth_range.hpp"

#include "engine/renderer.hpp"

namespace engine {
DepthRange& DepthRange::instance() {
    static DepthRange range = {
        .enabled = true,
        .near = 0.1f,
        .far = 1.0f,
        .length = 0.9f,
        .product = 0.1f,
        .inverse_length = 1.1111112f,
        .offset = -0.11111112f,
    };
    return range;
}
}
