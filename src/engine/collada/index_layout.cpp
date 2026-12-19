#include "engine/collada/index_layout.hpp"

#include "engine/allege.hpp"
#include "engine/collada/triangle_accumulator.hpp"
#include "engine/collada/vertex_accumulator.hpp"
#include "engine/collada/vertex_tables.hpp"
#include "engine/polygon_triangulation.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

namespace engine::collada {
void IndexLayout::convert_primitive_indices(std::uint32_t vertex_count, std::uint32_t const* indices, std::uint64_t index_limit, VertexTables const& tables,
                                            RefObject* material, TriangleAccumulator& accumulator) const {
    Vertex vertex;
    if (vertex_count == 4) {
        if (static_cast<std::uint32_t>(stride * 4) > index_limit) {
            return;
        }
        auto& unique = accumulator.unique;
        auto const first = unique.add_vertex(vertex, compose_vertex(vertex, indices, stride, tables));
        auto const* second_indices = indices + stride;
        auto const second = unique.add_vertex(vertex, compose_vertex(vertex, second_indices, stride, tables));
        auto const* third_indices = second_indices + stride;
        auto const third = unique.add_vertex(vertex, compose_vertex(vertex, third_indices, stride, tables));
        auto const* fourth_indices = third_indices + stride;
        auto const fourth = unique.add_vertex(vertex, compose_vertex(vertex, fourth_indices, stride, tables));
        auto& first_entry = accumulator.append_default_entry();
        first_entry.vertices = {static_cast<std::int32_t>(first), static_cast<std::int32_t>(second), static_cast<std::int32_t>(third)};
        first_entry.material = IntrusivePointer<RefObject>::retained(material);
        auto& second_entry = accumulator.append_default_entry();
        second_entry.vertices = {static_cast<std::int32_t>(third), static_cast<std::int32_t>(fourth), static_cast<std::int32_t>(first)};
        second_entry.material = IntrusivePointer<RefObject>::retained(material);
        return;
    }
    if (vertex_count == 3) {
        if (static_cast<std::uint32_t>(stride * 3) > index_limit) {
            return;
        }
        auto& entry = accumulator.append_default_entry();
        entry.material = IntrusivePointer<RefObject>::retained(material);
        auto& unique = accumulator.unique;
        entry.vertices[0] = static_cast<std::int32_t>(unique.add_vertex(vertex, compose_vertex(vertex, indices, stride, tables)));
        auto const* second_indices = indices + stride;
        entry.vertices[1] = static_cast<std::int32_t>(unique.add_vertex(vertex, compose_vertex(vertex, second_indices, stride, tables)));
        auto const* third_indices = second_indices + stride;
        entry.vertices[2] = static_cast<std::int32_t>(unique.add_vertex(vertex, compose_vertex(vertex, third_indices, stride, tables)));
        return;
    }
    if (vertex_count < 5) {
        return;
    }
    auto stride = this->stride;
    if (static_cast<std::uint32_t>(stride * vertex_count) > index_limit) {
        return;
    }
    std::size_t const count = vertex_count;
    std::vector<Vector3<float>> positions(count);
    std::vector<std::uint32_t> vertex_indices(count);
    std::vector<std::uint64_t> triangle_indices;
    auto const* cursor = indices;
    for (std::size_t index = 0; index != count; ++index) {
        auto const position_index = compose_vertex(vertex, cursor, stride, tables);
        positions[index] = vertex.position;
        vertex_indices[index] = static_cast<std::uint32_t>(accumulator.unique.add_vertex(vertex, position_index));
        stride = this->stride;
        cursor += stride;
    }
    if (!positions.empty()) {
        triangulate_polygon(&positions[0].x, count, sizeof(Vector3<float>), triangle_indices);
    }
    auto const triangle_count = triangle_indices.size() / 3;
    accumulator.entries.reserve(accumulator.entries.size() + triangle_count);
    if (triangle_count == 0) {
        return;
    }
    for (std::size_t triangle = 0; triangle != triangle_count; ++triangle) {
        auto const first = triangle_indices[triangle * 3];
        auto const second = triangle_indices[triangle * 3 + 1];
        auto const third = triangle_indices[triangle * 3 + 2];
        auto& entry = accumulator.append_default_entry();
        entry.vertices = {static_cast<std::int32_t>(vertex_indices[first]), static_cast<std::int32_t>(vertex_indices[second]),
                          static_cast<std::int32_t>(vertex_indices[third])};
        entry.material = IntrusivePointer<RefObject>::retained(material);
    }
}

IndexLayout::IndexLayout(std::vector<std::unique_ptr<Input>> const* inputs)
    : vertex_offset(UINT32_MAX),
      position_offset(UINT32_MAX),
      normal_offset(UINT32_MAX),
      texture_coordinate_0_offset(UINT32_MAX),
      texture_coordinate_1_offset(UINT32_MAX),
      color_offset(UINT32_MAX),
      stride(0) {
    for (auto const& input : *inputs) {
        auto const offset = input->offset;
        if (offset == UINT32_MAX) {
            continue;
        }
        auto const& semantic = input->semantic;
        auto assign = [offset](std::uint32_t& slot) {
            if (slot == UINT32_MAX) {
                slot = offset;
            }
        };
        if (semantic == "VERTEX") {
            assign(vertex_offset);
        } else if (semantic == "POSITION") {
            assign(position_offset);
        } else if (semantic == "NORMAL") {
            assign(normal_offset);
        } else if (semantic == "TEXCOORD") {
            if (texture_coordinate_0_offset == UINT32_MAX) {
                texture_coordinate_0_offset = offset;
            } else {
                assign(texture_coordinate_1_offset);
            }
        } else if (semantic == "COLOR") {
            assign(color_offset);
        }
        if (offset >= stride) {
            stride = offset + 1;
        }
    }
}

std::int32_t IndexLayout::compose_vertex(Vertex& vertex, std::uint32_t const* indices, std::uint64_t indices_size,
                                         VertexTables const& tables) const {
    std::int32_t result = -1;
    auto copied_base = false;
    if (vertex_offset != UINT32_MAX) {
        ASSERT(vertex_offset < indices_size);
        auto const index = indices[vertex_offset];
        if (tables.vertices.size() > index) {
            vertex = tables.vertices[index];
            result = static_cast<std::int32_t>(index);
            copied_base = true;
        }
    }
    if (!copied_base) {
        vertex.clear();
        result = -1;
    }
    if (position_offset != UINT32_MAX) {
        ASSERT(position_offset < indices_size);
        auto const index = indices[position_offset];
        if (tables.positions.size() > index) {
            vertex.position = tables.positions[index];
            if (result == -1) {
                result = static_cast<std::int32_t>(index);
            }
        }
    }
    if (normal_offset != UINT32_MAX) {
        ASSERT(normal_offset < indices_size);
        auto const index = indices[normal_offset];
        if (tables.normals.size() > index) {
            vertex.normal = tables.normals[index];
            vertex.normal = normalized(vertex.normal);
        }
    }
    if (texture_coordinate_0_offset != UINT32_MAX) {
        ASSERT(texture_coordinate_0_offset < indices_size);
        auto const index = indices[texture_coordinate_0_offset];
        if (tables.texture_coordinates_first.size() > index) {
            vertex.texture_coordinates[0] = tables.texture_coordinates_first[index];
        }
    }
    if (texture_coordinate_1_offset != UINT32_MAX) {
        ASSERT(texture_coordinate_1_offset < indices_size);
        auto const index = indices[texture_coordinate_1_offset];
        if (tables.texture_coordinates_second.size() > index) {
            vertex.texture_coordinates[1] = tables.texture_coordinates_second[index];
        }
    }
    if (color_offset != UINT32_MAX) {
        ASSERT(color_offset < indices_size);
        auto const index = indices[color_offset];
        if (tables.colors.size() > index) {
            vertex.color = tables.colors[index];
        }
    }
    return result;
}
}
