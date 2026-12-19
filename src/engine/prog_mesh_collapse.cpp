#include "engine/prog_mesh_collapse.hpp"

#include "engine/bounding_volume.hpp"
#include "engine/prog_mesh_corner.hpp"
#include "engine/standard_mesh.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

namespace {

template <typename Pointer>
void erase_first(std::vector<Pointer>& vector, Pointer value) {
    auto const position = std::find(vector.begin(), vector.end(), value);
    if (position == vector.end()) {
        return;
    }
    vector.erase(position);
}

}

void PMeshVertex::detach_edges() {
    if (signed_count(edges) < 1) {
        return;
    }
    auto remaining = static_cast<std::int64_t>(static_cast<std::uint32_t>(edges.size()));
    for (;;) {
        auto const previous = remaining;
        auto const last = remaining - 1;
        auto* const edge = edges[static_cast<std::uint32_t>(last)];
        erase_first(edge->vertices[0]->edges, edge);
        erase_first(edge->vertices[1]->edges, edge);
        if (previous <= 1) {
            return;
        }
        remaining = last;
    }
}

void PMeshStructure::unlink_and_delete(PMeshEdge* edge) {
    erase_first(edge->vertices[0]->edges, edge);
    erase_first(edge->vertices[1]->edges, edge);
    edge->vertices[0] = nullptr;
    edge->vertices[1] = nullptr;
    delete_edge(edge);
}

void PMeshStructure::retarget_face(PMeshFace* other, std::int64_t other_corner, PMeshVertex* from, PMeshVertex* to, std::uint32_t to_index,
                                   std::uint16_t to_value, ProgMeshCollapse* collapse) {
    auto* const owner = other->owner;
    erase_first(from->faces, other);
    if (from->faces.empty()) {
        from->removed = true;
    }
    to->faces.push_back(other);
    auto const corner = static_cast<std::size_t>(other_corner);
    other->vertex_indices[corner] = static_cast<std::int32_t>(to_index);
    other->vertices[corner] = to;
    other->corner_values[corner] = to_value;
    auto* const source = owner->mesh;
    Vector3<float> first_position;
    Vector3<float> second_position;
    Vector3<float> third_position;
    source->get_vertex_position(other->vertex_indices[0], &first_position);
    source->get_vertex_position(other->vertex_indices[1], &second_position);
    source->get_vertex_position(other->vertex_indices[2], &third_position);
    Plane<float> plane;
    plane.set_from_points(first_position, second_position, third_position, true);
    other->normal = plane.normal;
    collapse->add_vertex_change(owner, other->sub_object_face, static_cast<std::int32_t>(other_corner), to_value);
    for (std::int64_t slot = 2;; --slot) {
        auto* const adjacent = other->edges[static_cast<std::size_t>(slot)];
        if (adjacent->vertices[0] == from || adjacent->vertices[1] == from) {
            replace_adjacent_edge(other, adjacent, from, to);
        }
        if (slot == 0) {
            return;
        }
    }
}

void PMeshStructure::retire_face(PMeshEdge*& edge, PMeshFace* face, PMeshVertex* from, PMeshVertex* to, ProgMeshCollapse* collapse) {
    auto* const first_edge = face->edges[0];
    auto* touching = first_edge->touches_collapsed_vertex(from, to) ? first_edge : nullptr;
    auto* selected = first_edge->spans_collapsed_edge(from, to) ? nullptr : first_edge;
    auto* const second_edge = face->edges[1];
    if (second_edge->touches_collapsed_vertex(from, to)) {
        touching = second_edge;
    }
    selected = second_edge->spans_collapsed_edge(from, to) ? selected : second_edge;
    auto* const third_edge = face->edges[2];
    if (third_edge->touches_collapsed_vertex(from, to)) {
        touching = third_edge;
    }
    auto* const other_edge = third_edge->spans_collapsed_edge(from, to) ? selected : third_edge;
    std::erase(other_edge->faces, face);
    if (other_edge->faces.empty()) {
        unlink_and_delete(other_edge);
    }
    std::erase(touching->faces, face);
    if (touching->faces.empty()) {
        unlink_and_delete(touching);
    }
    face->remove_edge_slot(other_edge);
    face->remove_edge_slot(touching);
    face->remove_edge_slot(edge);
    for (auto* vertex : {face->vertices[0], face->vertices[1], face->vertices[2]}) {
        erase_first(vertex->faces, face);
        if (vertex->faces.empty()) {
            vertex->removed = true;
        }
    }
    collapse->add_face_removal(face->owner, face->sub_object_face);
    std::erase(edge->faces, face);
    if (edge->faces.empty()) {
        unlink_and_delete(edge);
        edge = nullptr;
    }
}

}
