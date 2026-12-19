#pragma once

#include <cstdint>

namespace engine {

struct IndexBuffer;

struct IndexRange {
    IndexBuffer* buffer = nullptr;
    std::uint32_t first = 0;
    std::uint32_t count = 0;
};

}
