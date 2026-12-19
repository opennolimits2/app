#include "engine/standard_face.hpp"

#include "engine/face_list.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace engine {
void StandardFace::read_triangle(MeshBase* mesh, std::int32_t triangle_index) {
    IntrusivePointer<RefObject> found_material;
    mesh->node_container()->triangle(triangle_index, vertices, &found_material);
    material = std::move(found_material);
}

bool StandardFace::contains_vertex(std::int32_t vertex) const {
    return vertices[0] == vertex || vertices[1] == vertex || vertices[2] == vertex;
}

bool StandardFace::merge_faces(StandardFace const* second, std::int32_t* quad) const {
    auto const first_shared = std::array{second->contains_vertex(vertices[0]), second->contains_vertex(vertices[1]), second->contains_vertex(vertices[2])};
    if (static_cast<int>(first_shared[0]) + static_cast<int>(first_shared[1]) + static_cast<int>(first_shared[2]) != 2) {
        return false;
    }
    auto const second_shared =
        std::array{contains_vertex(second->vertices[0]), contains_vertex(second->vertices[1]), contains_vertex(second->vertices[2])};
    if (static_cast<int>(second_shared[0]) + static_cast<int>(second_shared[1]) + static_cast<int>(second_shared[2]) != 2) {
        return false;
    }
    if (first_shared[0] && first_shared[1]) {
        quad[0] = vertices[2];
        quad[1] = vertices[0];
        quad[2] = vertices[1];
    } else if (first_shared[0] && first_shared[2]) {
        quad[0] = vertices[1];
        quad[1] = vertices[2];
        quad[2] = vertices[0];
    } else {
        quad[0] = vertices[0];
        quad[1] = vertices[1];
        quad[2] = vertices[2];
    }
    auto unshared = second->vertices[0];
    if (second_shared[0] && second_shared[2]) {
        unshared = second->vertices[1];
    }
    if (second_shared[0] && second_shared[1]) {
        unshared = second->vertices[2];
    }
    quad[3] = unshared;
    return true;
}
}
