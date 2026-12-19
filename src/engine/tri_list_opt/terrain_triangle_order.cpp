#include "engine/tri_list_opt/terrain_triangle_order.hpp"

#include "engine/runtime_exception.hpp"
#include "engine/tri_list_opt/tri_list_adapter.hpp"
#include "engine/tri_list_opt/triangle_ordering.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::tri_list_opt {
namespace {
struct LinearIndexAdapter : TriListAdapter {
    explicit LinearIndexAdapter(std::vector<std::int32_t>* indices) : indices(indices) {}

    std::int32_t index(std::size_t triangle, std::int32_t corner) const override {
        return (*indices)[triangle * 3 + static_cast<std::size_t>(static_cast<std::int64_t>(corner))];
    }

    void set_index(std::size_t triangle, std::int32_t corner, std::int32_t vertex) override {
        (*indices)[triangle * 3 + static_cast<std::size_t>(static_cast<std::int64_t>(corner))] = vertex;
    }

    std::vector<std::int32_t>* indices = nullptr;
};
}

void optimize_terrain_triangle_order(std::int32_t cache_size, std::vector<std::int32_t>& indices, char const*) {
    if (indices.empty()) {
        return;
    }
    auto const index_count = static_cast<std::uint64_t>(indices.size());
    if (index_count * 0xaaaaaaaaaaaaaaabull > 0x5555555555555555ull) {
        throw_runtime_exception("Invalid number of triangle indices");
    }
    std::uint64_t vertex_count = 0;
    for (std::uint64_t position = 0; position != index_count; ++position) {
        auto const index = indices[position];
        if (index < 0) {
            throw_runtime_exception("Invalid triangle index");
        }
        auto const next = static_cast<std::uint64_t>(static_cast<std::uint32_t>(index));
        vertex_count = vertex_count > next ? vertex_count : next + 1;
    }
    LinearIndexAdapter adapter(&indices);
    optimize_triangle_ordering(static_cast<std::uint32_t>(cache_size), vertex_count, index_count, &adapter, &adapter);
}
}
