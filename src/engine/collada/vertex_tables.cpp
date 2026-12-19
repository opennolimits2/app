#include "engine/collada/vertex_tables.hpp"

#include "engine/collada/scene_conversion.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

namespace engine::collada {
namespace {
void grow_vertices(std::vector<Vertex>& vertices, std::size_t count) {
    auto const current = vertices.size();
    if (count <= current) {
        return;
    }
    vertices.resize(count);
    for (auto index = current; index != count; ++index) {
        vertices[index].clear();
    }
}
}

void VertexTables::decode_vertex_inputs(std::unique_ptr<Input> const* begin, std::unique_ptr<Input> const* end, Mesh const* mesh) {
    vertices.clear();
    positions.clear();
    normals.clear();
    texture_coordinates_first.clear();
    texture_coordinates_second.clear();
    colors.clear();
    if (begin == end) {
        return;
    }
    std::vector<std::uint32_t> local_colors;
    std::vector<Vector3<float>> local_vectors;
    std::vector<Vector2<float>> local_coordinates;
    auto first_coordinates_read = false;
    auto colors_read = false;
    auto second_coordinates_read = false;
    for (auto input = begin; input != end; ++input) {
        auto const& semantic = (*input)->semantic;
        auto const& reference = (*input)->source;
        if (semantic == "POSITION") {
            positions.clear();
            if (auto const* source = mesh->find_referenced_source(reference)) {
                source->decode_vector3(positions);
            }
        } else if (semantic == "VERTEX") {
            vertices.clear();
            if (reference.c_str()[0] != '#') {
                continue;
            }
            if (!(mesh->vertices.id == reference.c_str() + 1)) {
                continue;
            }
            for (auto const& vertices_input : mesh->vertices.inputs) {
                auto const& vertices_semantic = vertices_input->semantic;
                auto const& vertices_reference = vertices_input->source;
                if (vertices_semantic == "POSITION") {
                    auto const* source = mesh->find_referenced_source(vertices_reference);
                    if (source == nullptr) {
                        continue;
                    }
                    source->decode_vector3(local_vectors);
                    grow_vertices(vertices, local_vectors.size());
                    for (std::size_t index = 0; index != local_vectors.size(); ++index) {
                        vertices[index].position = local_vectors[index];
                    }
                } else if (vertices_semantic == "NORMAL") {
                    auto const* source = mesh->find_referenced_source(vertices_reference);
                    if (source == nullptr) {
                        continue;
                    }
                    source->decode_vector3(local_vectors);
                    grow_vertices(vertices, local_vectors.size());
                    for (std::size_t index = 0; index != local_vectors.size(); ++index) {
                        vertices[index].normal = local_vectors[index];
                        vertices[index].normal = normalized(vertices[index].normal);
                    }
                } else if (vertices_semantic == "TEXCOORD") {
                    if (first_coordinates_read && second_coordinates_read) {
                        second_coordinates_read = true;
                        first_coordinates_read = true;
                        continue;
                    }
                    auto const second_before = first_coordinates_read || second_coordinates_read;
                    auto const first_before = first_coordinates_read;
                    second_coordinates_read = second_before;
                    first_coordinates_read = true;
                    auto const* source = mesh->find_referenced_source(vertices_reference);
                    if (source == nullptr) {
                        continue;
                    }
                    source->decode_vector2(local_coordinates);
                    std::size_t const slot = first_before ? 1 : 0;
                    grow_vertices(vertices, local_coordinates.size());
                    for (std::size_t index = 0; index != local_coordinates.size(); ++index) {
                        vertices[index].texture_coordinates[slot] = local_coordinates[index];
                    }
                } else if (vertices_semantic == "COLOR") {
                    if (colors_read) {
                        continue;
                    }
                    colors_read = true;
                    auto const* source = mesh->find_referenced_source(vertices_reference);
                    if (source == nullptr) {
                        continue;
                    }
                    source->decode_color(local_colors);
                    grow_vertices(vertices, local_colors.size());
                    for (std::size_t index = 0; index != local_colors.size(); ++index) {
                        vertices[index].color = local_colors[index];
                    }
                }
            }
        } else if (semantic == "NORMAL") {
            normals.clear();
            if (auto const* source = mesh->find_referenced_source(reference)) {
                source->decode_vector3(normals);
                for (auto& normal : normals) {
                    normal = normalized(normal);
                }
            }
        } else if (semantic == "TEXCOORD") {
            if (!first_coordinates_read) {
                texture_coordinates_first.clear();
                if (auto const* source = mesh->find_referenced_source(reference)) {
                    source->decode_vector2(texture_coordinates_first);
                }
                first_coordinates_read = true;
                continue;
            }
            if (!second_coordinates_read) {
                texture_coordinates_second.clear();
                if (auto const* source = mesh->find_referenced_source(reference)) {
                    source->decode_vector2(texture_coordinates_second);
                }
            }
            second_coordinates_read = true;
            first_coordinates_read = true;
        } else if (semantic == "COLOR") {
            if (colors_read) {
                continue;
            }
            colors.clear();
            if (auto const* source = mesh->find_referenced_source(reference)) {
                source->decode_color(colors);
            }
        }
    }
}
}
