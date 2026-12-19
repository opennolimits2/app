#include "engine/mesh_strip.hpp"

#include "engine/intrusive_pointer.hpp"
#include "engine/material.hpp"

#include <cstdint>
#include <memory>

namespace engine {
std::unique_ptr<MeshStrip> MeshStrip::copy_range(std::int32_t first, std::int32_t count) const {
    auto const vertex_total = static_cast<std::int32_t>(static_cast<std::uint32_t>(count) + 2);
    auto copy = std::make_unique<MeshStrip>();
    copy->vertex_count = vertex_total;
    copy->material = material;
    if (count >= -1) {
        copy->vertices.assign(vertices.begin() + first, vertices.begin() + first + vertex_total);
    }
    return copy;
}
}
