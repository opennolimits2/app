#pragma once

#include <cstddef>

namespace engine::tri_list_opt {

struct TriListAdapter;

void optimize_triangle_ordering(std::size_t cache_size, std::size_t vertex_count, std::size_t index_count, TriListAdapter* source,
                                TriListAdapter* destination);

}
