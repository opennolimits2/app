#pragma once

#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct BitmapSize {
    std::int32_t width = 0;
    std::int32_t height = 0;

    bool is_valid(bool allow_empty) const;
    bool storable() const;
    bool is_power_of_two() const;
    std::unique_ptr<std::uint32_t[]> allocate_pixels() const;
};
}
