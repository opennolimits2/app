#include "nolimits/terrain_vertex.hpp"

#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"

#include <cstdint>

namespace nolimits {
void TerrainVertex::store_layer_weight(std::uint32_t& current, std::uint32_t nibble, std::uint32_t shift) {
    auto const updated = (nibble << shift) | (current & ~(0xfu << shift));
    if (updated == current) {
        return;
    }
    layer_weights = updated;
    flags |= 0x4;
    current = updated;
}

namespace {
constexpr std::uint16_t vertex_weights_changed_flag = 0x4;
}

void TerrainVertex::normalize_weights(std::int32_t layer_count) {
    if (layer_count > 7) {
        return;
    }
    auto weights = layer_weights;
    auto shift = static_cast<std::uint32_t>(layer_count) << 2;
    auto remaining = static_cast<std::uint32_t>(layer_count) - 8u;
    auto layer = static_cast<std::uint32_t>(layer_count);
    do {
        manual_layer_flags = static_cast<std::uint8_t>(manual_layer_flags & ~(1u << layer));
        ++layer;
        auto const cleared = weights & ~(0xfu << (shift & 31u));
        if (cleared != weights) {
            layer_weights = cleared;
            flags = static_cast<std::uint16_t>(flags | vertex_weights_changed_flag);
            weights = cleared;
        }
        shift += 4;
    } while (remaining++ != 0xffffffffu);
}
}
