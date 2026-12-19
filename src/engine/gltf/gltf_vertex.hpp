#pragma once

#include "engine/color.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>

namespace engine {
struct StandardMesh;
}

namespace engine::gltf {
struct GltfSkinningInfluence {
    std::int32_t bone = -1;
    float weight = 0;
};

struct GltfVertex {
    Vector3<float> position;
    Vector3<float> normal;
    std::array<Vector2<float>, 2> texture_coordinates;
    PackedColor color_0 = {.channels = 0xffffffff};
    PackedColor color_1;
    bool has_second_color = false;
    std::array<GltfSkinningInfluence, 4> influences;

    bool less(GltfVertex const& right) const;
};
}
