#include "engine/vertex_conversion_scratch.hpp"

#include "engine/face_list.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/mesh_strip.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_face_list.hpp"
#include "engine/standard_face_material_less.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"
#include "engine/vertex_buffer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
namespace {
constexpr std::size_t INITIAL_TRIANGLE_CAPACITY = 3;

using TriangleVertices = std::array<std::int32_t, 3>;

bool uses_vertex(TriangleVertices const& vertices, std::int32_t vertex) {
    return vertices[0] == vertex || vertices[1] == vertex || vertices[2] == vertex;
}
}

VertexConversionElement* VertexConversionScratch::find_element(MeshBase* mesh, std::int32_t source_index) {
    for (auto& element : elements) {
        for (auto const& record : element.records) {
            if (record.vertex_index == source_index) {
                return &element;
            }
        }
    }
    std::vector<std::int32_t> triangles;
    triangles.reserve(INITIAL_TRIANGLE_CAPACITY);
    auto const triangle_total = static_cast<std::int32_t>(mesh->node_container()->triangle_count());
    if (triangle_total == 0) {
        return nullptr;
    }
    for (std::int32_t triangle_index = 0; triangle_index != triangle_total; ++triangle_index) {
        StandardFace triangle;
        triangle.read_triangle(mesh, triangle_index);
        if (uses_vertex(triangle.vertices, source_index)) {
            triangles.push_back(triangle_index);
        }
    }
    if (triangles.empty()) {
        return nullptr;
    }
    for (;;) {
        StandardFace listed_entry;
        StandardFace candidate_entry;
        auto grown = false;
        for (std::uint32_t position = 0; position != static_cast<std::uint32_t>(triangles.size()); ++position) {
            listed_entry.read_triangle(mesh, triangles[position]);
            for (std::int32_t candidate = 0; candidate != triangle_total; ++candidate) {
                if (std::find(triangles.begin(), triangles.end(), candidate) != triangles.end()) {
                    continue;
                }
                candidate_entry.read_triangle(mesh, candidate);
                auto const& listed = listed_entry.vertices;
                auto const& candidate_vertices = candidate_entry.vertices;
                auto const shares_edge = (uses_vertex(listed, candidate_vertices[0]) &&
                                          (uses_vertex(listed, candidate_vertices[1]) || uses_vertex(listed, candidate_vertices[2]))) ||
                                         (uses_vertex(listed, candidate_vertices[1]) && uses_vertex(listed, candidate_vertices[2]));
                if (!shares_edge) {
                    continue;
                }
                triangles.push_back(candidate);
                grown = true;
                break;
            }
            if (grown) {
                break;
            }
        }
        if (!grown) {
            break;
        }
    }
    elements.emplace_back();
    auto& element = elements.back();
    element.position = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    element.normal = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    for (auto const triangle_index : triangles) {
        StandardFace triangle;
        triangle.read_triangle(mesh, triangle_index);
        std::array<Vector3<float>, 3> corners;
        for (std::size_t corner = 0; corner != corners.size(); ++corner) {
            auto const vertex = triangle.vertices[corner];
            mesh->get_vertex_position(static_cast<std::uint32_t>(vertex), &corners[corner]);
            auto const recorded = std::any_of(element.records.begin(), element.records.end(),
                                              [vertex](auto const& record) { return record.vertex_index == vertex; });
            if (recorded) {
                continue;
            }
            element.records.push_back({.vertex_index = vertex, .position = corners[corner]});
            element.position.x = corners[corner].x + element.position.x;
            element.position.y = corners[corner].y + element.position.y;
            element.position.z = corners[corner].z + element.position.z;
        }
        Vector3<float> const first_edge = {.x = corners[1].x - corners[2].x, .y = corners[1].y - corners[2].y, .z = corners[1].z - corners[2].z};
        Vector3<float> const second_edge = {.x = corners[1].x - corners[0].x, .y = corners[1].y - corners[0].y, .z = corners[1].z - corners[0].z};
        Vector3<float> face_normal;
        cross_dispatched(first_edge, second_edge, face_normal);
        element.normal.x = face_normal.x + element.normal.x;
        element.normal.y = face_normal.y + element.normal.y;
        element.normal.z = face_normal.z + element.normal.z;
    }
    auto const record_count = static_cast<float>(element.records.size());
    auto const normal = element.normal;
    element.position.x = element.position.x / record_count;
    element.position.y = element.position.y / record_count;
    element.position.z = element.position.z / record_count;
    auto const length = std::sqrt(normal.z * normal.z + (normal.x * normal.x + normal.y * normal.y));
    if (length < 0x1p-22f) {
        element.normal.x = 0.0f;
        element.normal.y = 0.0f;
        element.normal.z = 0.0f;
        return &element;
    }
    auto const inverse_length = 1.0f / length;
    element.normal.x = normal.x * inverse_length;
    element.normal.y = normal.y * inverse_length;
    element.normal.z = normal.z * inverse_length;
    return &element;
}
}
