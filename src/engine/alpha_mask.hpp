#pragma once

#include "engine/file_path.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <vector>

namespace engine {
struct Bitmap;

struct AlphaMask {
    std::vector<std::uint32_t> bits;
    std::int32_t width = 0;
    std::int32_t height = 0;

    AlphaMask* assign(AlphaMask const& other);
    void clear();
    void assign_from_bitmap(Bitmap* bitmap);
    bool bit(std::int32_t column, std::int32_t row) const;
};
}
