#include "engine/allege.hpp"
#include "engine/collada/scene_conversion.hpp"
#include "engine/collada/vertex_accumulator.hpp"
#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/object_corner.hpp"
#include "engine/object_face.hpp"
#include "engine/object_file_data.hpp"
#include "engine/object_group.hpp"
#include "engine/object_material.hpp"
#include "engine/polygon_triangulation.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"
#include "engine/wavefront_classes.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
namespace {
constexpr std::size_t MAXIMUM_VERTEX_COUNT = 0x7ffffffe;

struct Polygon {
    Vector3<float> normal = {.x = 0, .y = 0, .z = 0};
    std::uint64_t smoothing_group = 0;
    std::int32_t material_index = -1;
    std::uint8_t skipped = 1;
    std::vector<ObjectCorner> corners;
    std::vector<std::array<std::uint64_t, 3>> triangles;

    void erase_duplicate_points(std::vector<ObjectPosition>& positions);
    void compute_provided_normals(ObjectFileData* data, std::vector<Vector3<float>>& normals) const;
    void compute_texture_coordinates(ObjectFileData* data, std::vector<Vector2<float>>& coordinates) const;
};

struct Scratch {
    std::vector<ObjectPosition> positions;
    std::vector<Vector3<float>> normals;
    std::vector<Vector2<float>> texture_coordinates;
    std::vector<std::uint64_t> triangulation;
};

ObjectCorner const& corner_at(Polygon const& polygon, std::size_t index) {
    ASSERT(polygon.corners.size() > index);
    return polygon.corners[index];
}

template <typename Element>
Element const& element_at(std::vector<Element> const& elements, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, elements.size());
    return elements[index];
}

Vector3<float> normalized_or_zero(Vector3<float> const& vector) {
    auto const length = std::sqrt(vector.z * vector.z + (vector.x * vector.x + vector.y * vector.y));
    if (!(length < 0x1p-22f)) {
        auto const inverse = 1.0f / length;
        return {.x = vector.x * inverse, .y = vector.y * inverse, .z = vector.z * inverse};
    }
    return {.x = 0, .y = 0, .z = 0};
}

}

namespace {

void Polygon::erase_duplicate_points(std::vector<ObjectPosition>& positions) {
    auto count = corners.size();
    for (auto index = count; index != 0; --index) {
        auto const next = index == count ? 0 : index;
        auto const& current = positions[index - 1];
        auto const& following = positions[next];
        if (current.x != following.x || current.y != following.y || current.z != following.z) {
            continue;
        }
        positions.erase(positions.begin() + static_cast<std::ptrdiff_t>(index - 1));
        ASSERT(corners.size() > index - 1);
        --count;
        corners.erase(corners.begin() + static_cast<std::ptrdiff_t>(index - 1));
    }
}

void prepare_polygon(ObjectFileData* data, ObjectGroup const* group, std::size_t face_index, Polygon& polygon, Scratch& scratch) {
    polygon.skipped = 1;
    polygon.normal = {.x = 0, .y = 0, .z = 0};
    polygon.corners.clear();
    polygon.triangles.clear();
    polygon.smoothing_group = 0;
    polygon.material_index = -1;
    auto const& face = element_at(group->faces, face_index);
    polygon.skipped = 0;
    polygon.material_index = face.material_index;
    polygon.smoothing_group = static_cast<std::uint32_t>(face.smoothing_group);
    auto const corner_count = face.corner_count;
    if (corner_count < 3) {
        polygon.skipped = 1;
        return;
    }
    for (std::size_t index = 0; index != corner_count; ++index) {
        auto const inline_count = face.inline_corners.size();
        polygon.corners.push_back(index < inline_count ? face.inline_corners[index] : face.extra_corners[index - inline_count]);
    }
    auto& positions = scratch.positions;
    positions.resize(corner_count);
    auto const position_count = static_cast<std::uint32_t>(data->positions.size());
    for (std::size_t index = 0; index != corner_count; ++index) {
        auto const position_index = static_cast<std::uint32_t>(corner_at(polygon, index).position);
        if (position_index == 0 || position_count < position_index) {
            polygon.skipped = 1;
            continue;
        }
        positions[index] = element_at(data->positions, position_index - 1);
    }
    polygon.erase_duplicate_points(positions);
    if (polygon.corners.size() <= 2) {
        polygon.skipped = 1;
        return;
    }
    if (polygon.skipped != 0) {
        return;
    }
    auto& triangulation = scratch.triangulation;
    if (!positions.empty()) {
        triangulate_polygon(&positions.front().x, positions.size(), sizeof(ObjectPosition), triangulation);
    }
    if (triangulation.size() < 3) {
        polygon.skipped = 1;
        return;
    }
    auto const triangle_count = triangulation.size() / 3;
    Vector3<float> accumulated = {.x = 0, .y = 0, .z = 0};
    for (std::size_t triangle = 0; triangle != triangle_count; ++triangle) {
        std::array<std::uint64_t, 3> const indices = {triangulation[triangle * 3], triangulation[triangle * 3 + 1],
                                                      triangulation[triangle * 3 + 2]};
        polygon.triangles.push_back(indices);
        auto const& first = positions[indices[0]];
        auto const& second = positions[indices[1]];
        auto const& third = positions[indices[2]];
        Vector3<float> result = {.x = 0, .y = 0, .z = 0};
        Vector3<float> const first_edge = {.x = second.x - third.x, .y = second.y - third.y, .z = second.z - third.z};
        Vector3<float> const second_edge = {.x = second.x - first.x, .y = second.y - first.y, .z = second.z - first.z};
        cross_dispatched(first_edge, second_edge, result);
        accumulated.x = result.x + accumulated.x;
        accumulated.y = result.y + accumulated.y;
        accumulated.z = result.z + accumulated.z;
    }
    polygon.normal = accumulated;
}

bool polygon_needs_computed_normals(ObjectFileData* data, Polygon const& polygon) {
    auto const normal_count = static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(data->normals.size())));
    auto needs_computed_normals = false;
    for (std::size_t index = 0; index != polygon.corners.size(); ++index) {
        auto const normal_index = static_cast<std::uint32_t>(corner_at(polygon, index).normal);
        if (normal_index == 0) {
            return true;
        }
        auto const beyond_end = normal_count < normal_index;
        needs_computed_normals = needs_computed_normals || beyond_end;
        if (beyond_end) {
            break;
        }
    }
    return needs_computed_normals;
}

void distribute_polygons_by_position(std::vector<Polygon> const& polygons, std::vector<std::vector<std::uint64_t>>& distribution) {
    for (std::size_t polygon_index = 0; polygon_index != polygons.size(); ++polygon_index) {
        auto const& polygon = polygons[polygon_index];
        if (polygon.skipped != 0) {
            continue;
        }
        for (std::size_t index = 0; index != polygon.corners.size(); ++index) {
            auto const position_index = static_cast<std::uint32_t>(corner_at(polygon, index).position);
            if (distribution.size() <= position_index) {
                distribution.resize(static_cast<std::size_t>(position_index) + 1);
            }
            distribution[position_index].push_back(polygon_index);
        }
    }
}

void Polygon::compute_provided_normals(ObjectFileData* data, std::vector<Vector3<float>>& normals) const {
    auto const normal_count = static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(data->normals.size())));
    for (std::size_t index = 0; index != corners.size(); ++index) {
        auto const normal_index = static_cast<std::uint32_t>(corner_at(*this, index).normal);
        ASSERT(normal_index != 0 && normal_count >= normal_index);
        auto const& source = element_at(data->normals, normal_index - 1);
        normals[index] = {.x = source.x, .y = source.y, .z = source.z};
        normals[index] = normalized_or_zero(normals[index]);
    }
}

void compute_smoothed_normals(std::vector<Polygon> const& polygons, std::size_t polygon_index, std::vector<std::vector<std::uint64_t>> const& distribution,
                              std::vector<Vector3<float>>& normals) {
    auto const& polygon = polygons[polygon_index];
    for (std::size_t index = 0; index != polygon.corners.size(); ++index) {
        normals[index] = polygon.normal;
        auto const position_index = static_cast<std::uint32_t>(corner_at(polygon, index).position);
        if (distribution.size() > position_index) {
            for (auto const neighbor_index : distribution[position_index]) {
                auto const& neighbor = polygons[neighbor_index];
                if (neighbor.smoothing_group != polygon.smoothing_group || neighbor_index == polygon_index || neighbor.skipped != 0) {
                    continue;
                }
                for (auto const& corner : neighbor.corners) {
                    if (static_cast<std::uint32_t>(corner.position) == position_index) {
                        normals[index].x = neighbor.normal.x + normals[index].x;
                        normals[index].y = neighbor.normal.y + normals[index].y;
                        normals[index].z = neighbor.normal.z + normals[index].z;
                        break;
                    }
                }
            }
        }
        normals[index] = normalized_or_zero(normals[index]);
    }
}

void Polygon::compute_texture_coordinates(ObjectFileData* data, std::vector<Vector2<float>>& coordinates) const {
    auto const texture_count = static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(data->texture_coordinates.size())));
    for (std::size_t index = 0; index != corners.size(); ++index) {
        auto const texture_index = static_cast<std::uint32_t>(corner_at(*this, index).texture);
        Vector2<float> coordinate = {.x = 0, .y = 0};
        if (texture_index != 0 && texture_index <= texture_count) {
            auto const& source = element_at(data->texture_coordinates, texture_index - 1);
            coordinate = {.x = source.x, .y = source.y};
        }
        coordinates[index] = coordinate;
    }
}

void convert_polygon_triangles(Polygon const& polygon, Scratch& scratch, std::vector<IntrusivePointer<Material>> const& materials, Material* default_material,
                               collada::VertexAccumulator& unique, std::vector<StandardFace>& entries) {
    Vertex vertex;
    vertex.clear();
    auto* material = default_material;
    if (polygon.material_index >= 0) {
        auto const material_index = static_cast<std::uint32_t>(polygon.material_index);
        if (material_index < materials.size()) {
            material = materials[material_index].get();
        }
    }
    for (auto const& triangle : polygon.triangles) {
        auto& entry = entries.emplace_back();
        for (std::size_t corner = 0; corner != 3; ++corner) {
            auto const index = triangle[corner];
            auto const& position = scratch.positions[index];
            vertex.position = {.x = position.x, .y = position.y, .z = position.z};
            vertex.normal = scratch.normals[index];
            vertex.texture_coordinates[0] = scratch.texture_coordinates[index];
            PackedColor color{.channels = vertex.color};
            color.set_red_fraction(position.color[0]);
            color.set_green_fraction(position.color[1]);
            color.set_blue_fraction(position.color[2]);
            color.set_alpha_fraction(position.color[3]);
            vertex.color = color.channels;
            entry.vertices[corner] = unique.index_or_add(vertex);
        }
        entry.material = IntrusivePointer<RefObject>::retained(material);
    }
}

void convert_group(ObjectFileData* data, ObjectGroup const* group, Model* model, std::vector<IntrusivePointer<Material>> const& materials, Material* default_material,
                   Scratch& scratch, collada::VertexAccumulator& unique, std::vector<StandardFace>& entries) {
    IntrusivePointer<StandardMesh> mesh;
    mesh.reset(new StandardMesh());
    auto node = create_node();
    {
        auto owner = create_node_owner();
        owner->set_mesh(mesh.get());
        node->set_owner(owner);
    }
    unique.indices.clear();
    entries.clear();
    mesh->set_name(group->name);
    node->set_name(group->name);
    std::size_t reserved_faces = 0;
    for (auto const& face : group->faces) {
        reserved_faces += face.corner_count < 2 ? 0 : face.corner_count - 2;
    }
    entries.reserve(reserved_faces);
    std::vector<Polygon> polygons(group->faces.size());
    std::vector<std::vector<std::uint64_t>> distribution;
    for (std::size_t polygon_index = 0; polygon_index != polygons.size(); ++polygon_index) {
        prepare_polygon(data, group, polygon_index, polygons[polygon_index], scratch);
    }
    for (std::size_t polygon_index = 0; polygon_index != polygons.size(); ++polygon_index) {
        auto& polygon = polygons[polygon_index];
        if (polygon.skipped != 0) {
            continue;
        }
        auto const corner_count = polygon.corners.size();
        scratch.positions.resize(corner_count);
        for (std::size_t index = 0; index != corner_count; ++index) {
            auto const position_index = static_cast<std::uint32_t>(corner_at(polygon, index).position);
            scratch.positions[index] = element_at(data->positions, position_index - 1);
        }
        auto const needs_computed_normals = polygon_needs_computed_normals(data, polygon);
        scratch.normals.resize(corner_count);
        if (!needs_computed_normals) {
            polygon.compute_provided_normals(data, scratch.normals);
        } else {
            if (distribution.empty()) {
                distribute_polygons_by_position(polygons, distribution);
            }
            compute_smoothed_normals(polygons, polygon_index, distribution, scratch.normals);
        }
        scratch.texture_coordinates.resize(corner_count);
        polygon.compute_texture_coordinates(data, scratch.texture_coordinates);
        convert_polygon_triangles(polygon, scratch, materials, default_material, unique, entries);
    }
    if (unique.indices.size() > MAXIMUM_VERTEX_COUNT) {
        throw_runtime_exception("Wavefront loader: too many vertices");
    }
    mesh.get()->resize_vertices(static_cast<std::int32_t>(unique.indices.size()), false);
    for (auto const& [vertex, index] : unique.indices) {
        mesh.get()->set_vertex(index, vertex);
    }
    auto const face_count = entries.size();
    if (face_count >= INT32_MAX) {
        throw_runtime_exception("Wavefront loader: too many faces");
    }
    mesh.get()->resize_node_entries(static_cast<std::int32_t>(face_count), false);
    for (std::size_t index = 0; index != face_count; ++index) {
        mesh.get()->set_node_entry(static_cast<std::int32_t>(index), entries[index]);
    }
    model->add_mesh(mesh.get());
    model->add_node(node.get());
    model->update_material_list();
}
}

IntrusivePointer<Model> convert_object_file(JobState&, ObjectFileData* data, FilePath const& directory, SceneLoadOptions*) {
    auto* const model = new Model();
    IntrusivePointer<Model> result{model};
    std::vector<IntrusivePointer<Material>> materials;
    Scratch scratch;
    collada::VertexAccumulator unique;
    std::vector<StandardFace> entries;
    FilePath texture_path;
    auto default_material = Material::create();
    default_material->reset();
    for (std::size_t index = 0; index != data->material_names.size(); ++index) {
        auto material = Material::create();
        auto const& names = data->material_names;
        ASSERT_VECTOR_INDEX(index, names.size());
        material->reset();
        material->set_name(names[index]);
        auto* const found = data->find_material(&names[index]);
        if (found != nullptr) {
            found->configure(material.get(), directory, texture_path);
        }
        materials.push_back(material);
    }
    for (std::size_t group_index = 0; group_index != data->groups.size(); ++group_index) {
        auto const* const group = element_at(data->groups, group_index).get();
        convert_group(data, group, model, materials, default_material.get(), scratch, unique, entries);
    }
    return result;
}
}
