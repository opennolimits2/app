#pragma once

#include "engine/game_object.hpp"

#include <cstdint>

namespace nolimits {
struct TerrainVertex {
    std::uint32_t layer_weights = 0;
    std::uint16_t height = 0;
    std::uint8_t flags = 0;
    std::uint8_t manual_layer_flags = 0;

    void set_height(float height);
    void normalize_weights(std::int32_t layer_count);
    float decoded_height() const;
    bool store_height(std::uint16_t new_height);
    void store_layer_weight(std::uint32_t& current, std::uint32_t nibble, std::uint32_t shift);
    void interpolate_from_pair(TerrainVertex const& first, TerrainVertex const& second);
    void interpolate_from_corners(TerrainVertex const& first, TerrainVertex const& second, TerrainVertex const& third, TerrainVertex const& fourth);
};
}
