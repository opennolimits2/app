#pragma once

#include <cstdint>
#include <vector>

namespace nolimits {

using TerrainIndexList = std::vector<std::int32_t>;

void append_tile_interior_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level);
void append_first_edge_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level);
void append_first_edge_transition_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level);
void append_second_edge_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level);
void append_second_edge_transition_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level);
void append_third_edge_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level);
void append_third_edge_transition_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level);
void append_fourth_edge_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level);
void append_fourth_edge_transition_indices(TerrainIndexList& indices, std::int32_t tile_size, std::int32_t level);

}
