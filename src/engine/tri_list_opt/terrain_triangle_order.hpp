#pragma once

#include <cstdint>
#include <vector>

namespace engine::tri_list_opt {

void optimize_terrain_triangle_order(std::int32_t cache_size, std::vector<std::int32_t>& indices, char const* label);

}
