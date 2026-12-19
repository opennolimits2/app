#include "engine/gltf/primitive_accessors.hpp"

#include <cstdint>

namespace engine::gltf {

void PrimitiveAccessors::decode_vertex(std::uint32_t index, GltfVertex& vertex) {
    if (position.valid) {
        position.decode_vec3_attribute(index, vertex.position, "unsupported position type=%d or component type=%d");
    }
    if (normal.valid) {
        normal.decode_vec3_attribute(index, vertex.normal, "unsupported normal type=%d or component type=%d");
    }
    if (texcoord_0.valid) {
        texcoord_0.decode_texcoord(vertex.texture_coordinates[0], 0, index);
    }
    if (texcoord_1.valid) {
        texcoord_1.decode_texcoord(vertex.texture_coordinates[1], 1, index);
    }
    if (color_0.valid) {
        color_0.decode_color(vertex.color_0, 0, index);
    }
    if (color_1.valid) {
        color_1.decode_color(vertex.color_1, 1, index);
        vertex.has_second_color = true;
    }
    if (weights_0.valid) {
        weights_0.decode_weights(index, vertex);
    }
    if (joints_0.valid) {
        joints_0.decode_joints(index, vertex);
    }
}

}
