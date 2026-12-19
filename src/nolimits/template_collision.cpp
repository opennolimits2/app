#include "nolimits/template_collision.hpp"

#include "engine/face_list.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material_shader.hpp"
#include "engine/matrix.hpp"
#include "engine/model.hpp"
#include "engine/node_cache.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/creation_mesh_template.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
bool TemplateCollision::is_empty() const {
    return nodes.empty();
}

namespace {
engine::Vector3<float> transformed_vertex(engine::MeshBase* mesh, std::int32_t index, engine::Matrix4x3rm<float> const& matrix,
                                        engine::Vector3<float>& position) {
    mesh->get_vertex_position(index, &position);
    engine::Vector3<float> result;
    engine::transform_point_matrix4x3rm_dispatched(matrix, position, result);
    return result;
}
}

void TemplateCollision::TriangleGroup::append_unique_vertex(std::int32_t value) {
    if (std::find(vertices.begin(), vertices.end(), value) != vertices.end()) {
        return;
    }
    vertices.push_back(value);
}

void TemplateCollision::TriangleGroup::normalize() {
    auto const x = normal.x;
    auto const y = normal.y;
    auto const squared_y = y * y;
    auto const z = normal.z;
    auto const length = std::sqrt(z * z + (x * x + squared_y));
    if (length < 0x1p-22f) {
        normal.x = 0.0f;
        normal.y = 0.0f;
        normal.z = 0.0f;
        return;
    }
    auto const scale = 1.0f / length;
    normal.x = x * scale;
    normal.y = y * scale;
    normal.z = z * scale;
}

void TemplateCollision::emit_collision_nodes(std::vector<TriangleGroup>& groups, engine::MeshBase* mesh, engine::Matrix4x3rm<float> const& matrix,
                                             bool is_nut) {
    for (auto& group : groups) {
        auto const count = group.vertices.size();
        if (count < 3) {
            continue;
        }
        group.normalize();
        auto const* const vertices = group.vertices.data();
        engine::Vector3<float> scratch;
        auto sum = transformed_vertex(mesh, vertices[0], matrix, scratch);
        for (std::size_t index = 1; index != count; ++index) {
            auto const position = transformed_vertex(mesh, vertices[index], matrix, scratch);
            sum.x = sum.x + position.x;
            sum.y = sum.y + position.y;
            sum.z = sum.z + position.z;
        }
        auto const divisor = static_cast<float>(count);
        engine::Vector3<float> const center = {.x = sum.x / divisor, .y = sum.y / divisor, .z = sum.z / divisor};
        auto radius = 0.0f;
        for (std::size_t index = 0; index != count; ++index) {
            auto const position = transformed_vertex(mesh, vertices[index], matrix, scratch);
            auto const delta_x = position.x - center.x;
            auto const delta_y = position.y - center.y;
            auto const delta_z = position.z - center.z;
            auto const squared_y = delta_y * delta_y;
            auto const distance = std::sqrt(delta_z * delta_z + (delta_x * delta_x + squared_y));
            radius = distance > radius ? distance : radius;
        }
        nodes.push_back({.position = center, .direction = group.normal, .size = radius, .nut = is_nut});
    }
}

void TemplateCollision::collect_mesh(engine::Model* model, engine::NodeCache& cache, bool remove_meshes, std::int32_t index) {
    auto mesh = model->mesh_reference(index);
    auto const* const name = mesh->name.c_str();
    auto const is_nut = engine::starts_with(name, "SPECIALNUT");
    if (!is_nut && !engine::starts_with(mesh->name.c_str(), "SPECIALBOLT")) {
        return;
    }
    engine::Matrix4x3rm<float> matrix = {.rows = {{{{1.0f, 0.0f, 0.0f, 0.0f}}, {{0.0f, 1.0f, 0.0f, 0.0f}}, {{0.0f, 0.0f, 1.0f, 0.0f}}}}};
    auto const node = model->node_of_mesh(mesh.get());
    if (node.get() != nullptr) {
        auto reference = cache.acquire(node.get());
        reference->update(0.0);
        matrix = reference->world;
    }
    auto* const container = mesh->node_container();
    auto const triangle_total = static_cast<std::int32_t>(container->triangle_count());
    std::vector<TriangleGroup> groups;
    if (triangle_total != 0) {
        groups.reserve(static_cast<std::size_t>(triangle_total));
        for (std::int32_t triangle_index = 0; triangle_index != triangle_total; ++triangle_index) {
            std::array<std::int32_t, 3> indices;
            mesh->node_container()->triangle(triangle_index, indices, nullptr);
            std::array<engine::Vector3<float>, 3> corners;
            for (std::size_t corner = 0; corner != corners.size(); ++corner) {
                corners[corner] = transformed_vertex(mesh.get(), indices[corner], matrix, corners[corner]);
            }
            engine::Vector3<float> normal;
            engine::triangle_normal(corners[0], corners[1], corners[2], normal);
            auto const touches = [&indices](TriangleGroup const& group) {
                return std::ranges::any_of(group.vertices, [&indices](std::int32_t entry) {
                    return entry == indices[0] || entry == indices[1] || entry == indices[2];
                });
            };
            auto const group = std::ranges::find_if(groups, touches);
            if (group == groups.end()) {
                groups.push_back({.normal = normal, .vertices = {indices[0], indices[1], indices[2]}});
                continue;
            }
            group->append_unique_vertex(indices[0]);
            group->append_unique_vertex(indices[1]);
            group->append_unique_vertex(indices[2]);
            group->normal.x = normal.x + group->normal.x;
            group->normal.y = normal.y + group->normal.y;
            group->normal.z = normal.z + group->normal.z;
        }
        if (!groups.empty()) {
            emit_collision_nodes(groups, mesh.get(), matrix, is_nut);
        }
    }
    if (remove_meshes) {
        model->remove_mesh(index);
    }
}

void TemplateCollision::build_collision_nodes(engine::Model* model, bool remove_meshes) {
    engine::NodeCache cache;
    auto const mesh_total = static_cast<std::int32_t>(model->mesh_count());
    if (mesh_total < 1) {
        return;
    }
    for (auto current = mesh_total;;) {
        auto const index = current - 1;
        collect_mesh(model, cache, remove_meshes, index);
        if (current <= 1) {
            return;
        }
        current = index;
    }
}
}
