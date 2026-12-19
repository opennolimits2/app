#pragma once

#include "engine/flags.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct Bc4Block {
    std::uint8_t first_red = 0;
    std::uint8_t second_red = 0;
    std::array<std::uint8_t, 6> indices = {};

    void find_closest_indices(float const* texels);

private:
    float palette_value(std::size_t index) const;
};
}
