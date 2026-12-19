#include "engine/gltf/gltf_vertex.hpp"

namespace engine::gltf {

namespace {

template <typename Value>
bool is_decided(Value left, Value right, bool& less) {
    if (left < right) {
        less = true;
        return true;
    }
    if (left != right) {
        less = false;
        return true;
    }
    return false;
}

}

bool GltfVertex::less(GltfVertex const& right) const {
    auto less = false;
    auto const decided = is_decided(position.x, right.position.x, less) || is_decided(position.y, right.position.y, less) ||
                         is_decided(position.z, right.position.z, less) || is_decided(normal.x, right.normal.x, less) ||
                         is_decided(normal.y, right.normal.y, less) || is_decided(normal.z, right.normal.z, less) ||
                         is_decided(texture_coordinates[0].x, right.texture_coordinates[0].x, less) ||
                         is_decided(texture_coordinates[0].y, right.texture_coordinates[0].y, less) ||
                         is_decided(texture_coordinates[1].x, right.texture_coordinates[1].x, less) ||
                         is_decided(texture_coordinates[1].y, right.texture_coordinates[1].y, less) ||
                         is_decided(color_0.channels, right.color_0.channels, less) ||
                         is_decided(has_second_color, right.has_second_color, less) ||
                         is_decided(color_1.channels, right.color_1.channels, less) ||
                         is_decided(influences[0].bone, right.influences[0].bone, less) ||
                         is_decided(influences[0].weight, right.influences[0].weight, less) ||
                         is_decided(influences[1].bone, right.influences[1].bone, less) ||
                         is_decided(influences[1].weight, right.influences[1].weight, less) ||
                         is_decided(influences[2].bone, right.influences[2].bone, less) ||
                         is_decided(influences[2].weight, right.influences[2].weight, less) ||
                         is_decided(influences[3].bone, right.influences[3].bone, less) ||
                         is_decided(influences[3].weight, right.influences[3].weight, less);
    return decided && less;
}

}
