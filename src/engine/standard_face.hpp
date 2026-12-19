#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <vector>

namespace engine {
struct MeshBase;

struct StandardFace {
    IntrusivePointer<RefObject> material;
    std::array<std::int32_t, 3> vertices = {std::numeric_limits<std::int32_t>::max(), std::numeric_limits<std::int32_t>::max(),
                                            std::numeric_limits<std::int32_t>::max()};

    StandardFace() = default;
    StandardFace(std::int32_t first, std::int32_t second, std::int32_t third, RefObject* shared_material)
        : material(IntrusivePointer<RefObject>::retained(shared_material)), vertices{first, second, third} {}

    bool contains_vertex(std::int32_t vertex) const;
    bool merge_faces(StandardFace const* second, std::int32_t* quad) const;
    void read_triangle(MeshBase* mesh, std::int32_t triangle_index);
};
}
