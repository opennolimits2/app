#pragma once

#include "engine/semaphore.hpp"

#include <cstdint>

namespace engine {
struct VideoPlane;

struct YCbCrPlane {
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::int32_t stride = 0;
    std::uint8_t* data = nullptr;

    std::uint64_t area() const;
    void copy_rows(VideoPlane const& target, bool flip, std::int32_t start, std::int32_t end) const;
};
}
