#pragma once

#include <cstddef>
#include <cstdint>

namespace engine {
struct Shader;

struct RenderStateCacheEntry {
    Shader const* shader = nullptr;
    std::int32_t bit_set_index = 0;
    float factor = 0;
};
}
