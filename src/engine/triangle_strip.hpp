#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct StandardFace;

struct TriangleStrip {
    std::vector<std::int32_t> indices;
    IntrusivePointer<RefObject> material;
};

struct TriangleStripList {
    std::vector<std::unique_ptr<TriangleStrip>> strips;

    void merge_strips();
};

using TriangleStripListPointer = std::unique_ptr<TriangleStripList>;

TriangleStripListPointer build_triangle_strips(std::vector<StandardFace>* triangles);
}
