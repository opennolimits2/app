#pragma once

#include <cstdint>

namespace engine {

struct MappedPixels {
    void* pixels = nullptr;
    std::int64_t row_bytes = 0;
};

}
