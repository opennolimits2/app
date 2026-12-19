#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace engine {
struct StripFace {
    IntrusivePointer<RefObject> material;
    std::vector<StripFace*> neighbors;
    std::array<std::int32_t, 3> vertices = {-1, -1, -1};
    bool visited = false;
    bool consumed = false;

    static void link_neighbors(StripFace* first, StripFace* last);
};
}
