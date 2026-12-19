#include "engine/scene_model.hpp"

#include "engine/allege.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_face_material_less.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/tri_list_opt/tri_list_adapter.hpp"
#include "engine/tri_list_opt/triangle_ordering.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

namespace {

struct FaceWithOffsetAdapter : tri_list_opt::TriListAdapter {
    FaceWithOffsetAdapter(std::vector<StandardFace>* entries, std::size_t first_triangle) : entries(entries), first_triangle(first_triangle) {}

    std::int32_t index(std::size_t triangle, std::int32_t corner) const override {
        auto& entry = entries->data()[first_triangle + triangle];
        return entry.vertices[static_cast<std::size_t>(static_cast<std::int64_t>(corner))];
    }

    void set_index(std::size_t triangle, std::int32_t corner, std::int32_t vertex) override {
        auto& entry = entries->data()[first_triangle + triangle];
        entry.vertices[static_cast<std::size_t>(static_cast<std::int64_t>(corner))] = vertex;
    }

    std::vector<StandardFace>* entries = nullptr;
    std::size_t first_triangle = 0;
};
}

void optimize_triangle_strips(std::uint32_t level, std::vector<StandardFace>& triangles, char const*) {
    std::sort(triangles.begin(), triangles.end(), StandardFaceMaterialLess{});
    if (triangles.empty()) {
        return;
    }
    auto const total = triangles.size();
    std::size_t start = 0;
    std::size_t next_start = 0;
    do {
        auto* const entries = triangles.data();
        auto* const material = entries[start].material.get();
        std::size_t run = 1;
        while (true) {
            next_start = start + run;
            if (next_start >= total) {
                break;
            }
            if (entries[next_start].material.get() != material) {
                break;
            }
            ++run;
        }
        ASSERT(run != 0 && next_start <= total);
        std::uint64_t vertex_count = 0;
        for (std::size_t offset = 0; offset != run; ++offset) {
            auto const& entry = entries[start + offset];
            for (auto const vertex : entry.vertices) {
                if (vertex < 0) {
                    throw_runtime_exception("Invalid triangle index");
                }
                auto const next = static_cast<std::uint64_t>(static_cast<std::uint32_t>(vertex));
                vertex_count = vertex_count > next ? vertex_count : next + 1;
            }
        }
        FaceWithOffsetAdapter adapter(&triangles, start);
        tri_list_opt::optimize_triangle_ordering(level, vertex_count, run * 3, &adapter, &adapter);
        start = next_start;
    } while (next_start < total);
}
}
