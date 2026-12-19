#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace engine {
struct MeshStrip {
    IntrusivePointer<RefObject> material;
    std::int32_t vertex_count = 0;
    std::vector<std::int32_t> vertices;

    MeshStrip() = default;
    MeshStrip(MeshStrip const&) = delete;
    MeshStrip& operator=(MeshStrip const&) = delete;
    MeshStrip(MeshStrip&&) = default;
    MeshStrip& operator=(MeshStrip&&) = default;

    std::unique_ptr<MeshStrip> copy_range(std::int32_t first, std::int32_t count) const;
};
}
