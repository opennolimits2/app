#include "nolimits/creation_mesh_builder.hpp"

#include "engine/allege.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/optimized_collision_mesh.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"
#include "nolimits/band_m_ring_list.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_vertex.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/final_render_support_tube.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/ride.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
void CreationMeshBuilder::apply_binormal(engine::Vector3<float> const& new_binormal, bool flipped) {
    binormal = new_binormal;
    orthonormalize_binormal();
    update_tangent(flipped);
}

namespace {
using Matrix = engine::Matrix4x3rm<float>;

using Vector3 = engine::Vector3<float>;

Vector3 oriented(Vector3 const& vector, Matrix const* top, bool normalizes) {
    if (vector.x == 0 && vector.y == 0 && vector.z == 0) {
        return {};
    }
    auto result = top != nullptr ? top->rotate_vector(vector) : vector;
    if (normalizes) {
        result = engine::normalized(result);
    }
    return result;
}
}

void CreationMeshBuilder::set_default_material(engine::RefObject* material) {
    default_material = engine::IntrusivePointer<engine::RefObject>::retained(material);
}

void CreationMeshBuilder::orthonormalize_binormal() {
    auto const projection = engine::dot(normal, binormal);
    auto const projected = normal * projection;
    binormal = engine::normalized(binormal - projected);
}

void CreationMeshBuilder::update_tangent(bool flipped) {
    engine::cross_dispatched(binormal, normal, tangent);
    if (flipped) {
        tangent = {.x = -tangent.x, .y = -tangent.y, .z = -tangent.z};
    }
}

void CreationMeshBuilder::set_normal_from_triangle(Vector3 const& first, Vector3 const& second, Vector3 const& third) {
    Vector3 result;
    engine::triangle_normal(first, second, third, result);
    normal = result;
}

engine::Matrix4x3rm<float>* CreationMeshBuilder::top_matrix() {
    if (matrices.empty()) {
        return nullptr;
    }
    return &matrices.back();
}

engine::Matrix4x3rm<float> const* CreationMeshBuilder::top_matrix() const {
    if (matrices.empty()) {
        return nullptr;
    }
    return &matrices.back();
}

engine::Matrix4x3rm<float> CreationMeshBuilder::current_matrix() const {
    if (matrices.empty()) {
        return Matrix::identity();
    }
    return matrices.back();
}

void CreationMeshBuilder::push_matrix() {
    if (matrices.empty()) {
        matrices.push_back(Matrix::identity());
        return;
    }
    auto const top = matrices.back();
    matrices.push_back(top);
}

void CreationMeshBuilder::pop_matrix() {
    if (!matrices.empty()) {
        matrices.pop_back();
    }
}

void CreationMeshBuilder::translate(float x, float y, float z) {
    if (auto* const top = top_matrix(); top != nullptr) {
        top->translate_locally(x, y, z);
        return;
    }
    matrices.push_back({.rows = {{{1, 0, 0, x}, {0, 1, 0, y}, {0, 0, 1, z}}}});
}

void CreationMeshBuilder::multiply(Matrix const& matrix) {
    if (auto* const top = top_matrix(); top != nullptr) {
        *top = *top * matrix;
        return;
    }
    matrices.push_back(matrix);
}

void CreationMeshBuilder::rotate_around_x(float angle) {
    if (angle == 0) {
        return;
    }
    if (auto* const top = top_matrix(); top != nullptr) {
        top->rotate_locally_around_x(angle);
        return;
    }
    Matrix rotation;
    rotation.set_rotation_around_x(angle);
    multiply(rotation);
}

void CreationMeshBuilder::rotate_around_y(float angle) {
    if (angle == 0) {
        return;
    }
    if (auto* const top = top_matrix(); top != nullptr) {
        top->rotate_locally_around_y(angle);
        return;
    }
    Matrix rotation;
    rotation.set_rotation_around_y(angle);
    multiply(rotation);
}

void CreationMeshBuilder::rotate_around_z(float angle) {
    if (angle == 0) {
        return;
    }
    if (auto* const top = top_matrix(); top != nullptr) {
        top->rotate_locally_around_z(angle);
        return;
    }
    Matrix rotation;
    rotation.set_rotation_around_z(angle);
    multiply(rotation);
}

void CreationMeshBuilder::scale(float factor) {
    if (factor == 1) {
        return;
    }
    if (auto* const top = top_matrix(); top != nullptr) {
        for (auto& row : top->rows) {
            row[0] = row[0] * factor;
            row[1] = row[1] * factor;
            row[2] = row[2] * factor;
        }
        return;
    }
    matrices.push_back({.rows = {{{factor, 0, 0, 0}, {0, factor, 0, 0}, {0, 0, factor, 0}}}});
}

void CreationMeshBuilder::set_matrix(Matrix const& matrix) {
    if (auto* const top = top_matrix(); top != nullptr) {
        *top = matrix;
        return;
    }
    matrices.push_back(matrix);
}

std::int32_t CreationMeshBuilder::vertex_count() const {
    return mesh->get_vertex_count();
}

std::int32_t CreationMeshBuilder::add_vertex(Vector3 const& position) {
    auto const index = vertex_count();
    ASSERT(static_cast<std::uint32_t>(index) < 0x7fffffffU);
    auto const* const top = top_matrix();
    CreationVertex vertex;
    vertex.has_tangent_space = has_tangent_space;
    engine::Vector2<float> projected;
    auto const projects = projects_texture_coordinates;
    if (projects) {
        auto const& u_row = texture_projection[0];
        auto const& v_row = texture_projection[1];
        projected.x = u_row[0] * position.x + u_row[1] * position.y + u_row[2] * position.z + u_row[3];
        projected.y = v_row[3] + (v_row[0] * position.x + position.y * v_row[1] + v_row[2] * position.z);
    }
    if (top != nullptr) {
        engine::transform_point_matrix4x3rm_dispatched(*top, position, vertex.vertex.position);
    } else {
        vertex.vertex.position = position;
    }
    auto const normalizes = normalizes_vectors;
    vertex.vertex.normal = oriented(normal, top, normalizes);
    vertex.vertex.color = color;
    vertex.vertex.texture_coordinates[0] = texture_coordinate;
    vertex.vertex.texture_coordinates[1] = projects ? projected : second_texture_coordinate;
    vertex.tangent = oriented(tangent, top, normalizes);
    vertex.binormal = oriented(binormal, top, normalizes);
    mesh->add_vertex(vertex);
    return index;
}

std::int32_t CreationMeshBuilder::add_vertex_from(engine::Vertex const& vertex) {
    normal = vertex.normal;
    color = vertex.color;
    texture_coordinate = vertex.texture_coordinates[0];
    second_texture_coordinate = vertex.texture_coordinates[1];
    return add_vertex(vertex.position);
}

void CreationMeshBuilder::add_face(std::int32_t first, std::int32_t second, std::int32_t third, engine::RefObject* material) {
    engine::StandardFace face(first, second, third, material != nullptr ? material : default_material.get());
    mesh->active_face_list()->add(face);
}

void CreationMeshBuilder::add_quad(std::int32_t first, std::int32_t second, std::int32_t third, std::int32_t fourth, engine::RefObject* material) {
    add_face(first, second, fourth, material);
    add_face(fourth, second, third, material);
}

void CreationMeshBuilder::add_triangle(Vector3 const& first, Vector3 const& second, Vector3 const& third, engine::RefObject* material) {
    auto const first_index = add_vertex(first);
    auto const second_index = add_vertex(second);
    auto const third_index = add_vertex(third);
    add_face(first_index, second_index, third_index, material);
}

void CreationMeshBuilder::add_quad_at(Vector3 const& first, Vector3 const& second, Vector3 const& third, Vector3 const& fourth,
                                      engine::RefObject* material) {
    auto const first_index = add_vertex(first);
    auto const second_index = add_vertex(second);
    auto const third_index = add_vertex(third);
    auto const fourth_index = add_vertex(fourth);
    add_quad(first_index, second_index, third_index, fourth_index, material);
}

void CreationMeshBuilder::add_quad_of_last_vertices(engine::RefObject* material) {
    auto const count = vertex_count();
    ASSERT(count > 3);
    add_quad(count - 4, count - 3, count - 2, count - 1, material);
}

void CreationMeshBuilder::add_flat_quad(Vector3 const& first, Vector3 const& second, Vector3 const& third, Vector3 const& fourth,
                                        engine::RefObject* material) {
    Vector3 corner;
    engine::cross_dispatched(second - third, second - first, corner);
    auto sum = corner + Vector3{};
    engine::cross_dispatched(third - fourth, third - second, corner);
    sum = sum + corner;
    engine::cross_dispatched(fourth - first, fourth - third, corner);
    sum = sum + corner;
    engine::cross_dispatched(first - second, first - fourth, corner);
    sum = sum + corner;
    auto const sum_length = engine::length(sum);
    if (sum_length < 0x1p-22f || sum_length == 0) {
        normal = {.x = 1, .y = 0, .z = 0};
    } else {
        normal = sum * (1 / sum_length);
    }
    auto const first_index = add_vertex(first);
    auto const second_index = add_vertex(second);
    auto const third_index = add_vertex(third);
    auto const fourth_index = add_vertex(fourth);
    add_quad(first_index, second_index, third_index, fourth_index, material);
}

void CreationMeshBuilder::add_triangle_fan(std::int32_t first_vertex, std::int32_t vertex_count, bool flipped) {
    if (vertex_count < 3) {
        return;
    }
    auto const triangles = vertex_count - 2;
    for (std::int32_t index = 0; index != triangles; ++index) {
        engine::StandardFace face;
        face.material = default_material;
        auto const base = first_vertex + index;
        if (flipped) {
            face.vertices = {base + 1, base + 2, first_vertex};
        } else {
            face.vertices = {first_vertex, base + 2, base + 1};
        }
        mesh->active_face_list()->add(face);
    }
}

void CreationMeshBuilder::add_wedge(float depth, float height, float width, engine::RefObject* material) {
    auto const negative_half_width = -(width * 0.5f);
    auto const half_width = width * 0.5f;
    Vector3 const bottom_left = {.x = negative_half_width, .y = 0, .z = 0};
    Vector3 const bottom_right = {.x = half_width, .y = 0, .z = 0};
    Vector3 const top_left = {.x = negative_half_width, .y = height, .z = 0};
    Vector3 const top_right = {.x = half_width, .y = height, .z = 0};
    Vector3 const far_left = {.x = negative_half_width, .y = 0, .z = depth};
    Vector3 const far_right = {.x = half_width, .y = 0, .z = depth};
    Vector3 side_normal;
    engine::triangle_normal(bottom_left, far_left, top_left, side_normal);
    normal = side_normal;
    add_triangle(bottom_left, far_left, top_left, material);
    engine::triangle_normal(bottom_right, top_right, far_right, side_normal);
    normal = side_normal;
    add_triangle(bottom_right, top_right, far_right, material);
    add_flat_quad(top_right, top_left, far_left, far_right, material);
}

engine::Vector3<float> CreationMeshBuilder::doubled_translation() const {
    if (matrices.empty()) {
        return {};
    }
    auto const& top = matrices.back();
    return {.x = top.rows[0][3] + top.rows[0][3], .y = top.rows[1][3] + top.rows[1][3], .z = top.rows[2][3] + top.rows[2][3]};
}

CreationMeshBuilder::CreationMeshBuilder() {
    mesh.reset(new CreationMesh());
    meshes.push_back(mesh);
}

void CreationMeshBuilder::start_new_mesh() {
    mesh.reset();
    mesh.reset(new CreationMesh());
    meshes.push_back(mesh);
}

void CreationMeshBuilder::start_continuation_mesh(std::int32_t carried_vertex_count) {
    std::vector<engine::Vertex> carried_vertices;
    if (carried_vertex_count >= 1) {
        carried_vertices.resize(static_cast<std::uint32_t>(carried_vertex_count));
        auto index = mesh->get_vertex_count() - carried_vertex_count;
        for (auto& carried_vertex : carried_vertices) {
            mesh->get_vertex(index, &carried_vertex);
            ++index;
        }
    }
    auto* const finished_mesh = mesh.get();
    finished_mesh->merge_face_lists();
    finished_mesh->remove_unreferenced_vertices();
    if (engine::EngineInitParameters::instance().vertex_cache_size >= 1) {
        finished_mesh->reorder_vertices_by_first_use();
    }
    apply_box_texture_mapping(finished_mesh, {});
    start_new_mesh();
    for (auto const& carried_vertex : carried_vertices) {
        add_vertex_from(carried_vertex);
    }
}

void CreationMeshBuilder::merge_compatible_meshes() {
    for (auto const& other : meshes) {
        if (!mesh->can_merge(other.get())) {
            continue;
        }
        mesh->merge(other.get());
    }
    meshes.clear();
    meshes.push_back(mesh);
}

void CreationMeshBuilder::emit_vertex(CreationVertex const& source) {
    normal = source.vertex.normal;
    color = source.vertex.color;
    texture_coordinate = source.vertex.texture_coordinates[0];
    second_texture_coordinate = source.vertex.texture_coordinates[1];
    tangent = source.tangent;
    binormal = source.binormal;
    add_vertex(source.vertex.position);
}

void CreationMeshBuilder::append_model_with_matrix(CreationMeshTemplate const* model, engine::Matrix4x3rm<float> const& matrix) {
    push_matrix();
    multiply(matrix);
    model->append_model_to_builder(this, {.scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f}}, nullptr);
    pop_matrix();
}

void CreationMeshBuilder::add_textured_box(engine::RefObject* material, bool open_ends, float minimum_x, float maximum_x, float minimum_y, float maximum_y,
                                           float minimum_z, float maximum_z) {
    auto const top_random_u = engine::random_fraction();
    auto const width = maximum_x - minimum_x;
    auto const top_random_v = engine::random_fraction();
    auto const depth = maximum_z - minimum_z;
    auto const side_u = static_cast<float>(engine::random_fraction());
    auto const side_u_end = width + side_u;
    auto const side_v = static_cast<float>(engine::random_fraction());
    auto const height = maximum_y - minimum_y;
    auto const side_v_end = height + side_v;
    auto const end_u = static_cast<float>(engine::random_fraction());
    auto const end_u_end = depth + end_u;
    auto const end_v = static_cast<float>(engine::random_fraction());
    auto const end_v_end = height + end_v;
    std::array<engine::Vector3<float>, 8> const corners = {{
        {.x = minimum_x, .y = minimum_y, .z = minimum_z},
        {.x = minimum_x, .y = minimum_y, .z = maximum_z},
        {.x = maximum_x, .y = minimum_y, .z = maximum_z},
        {.x = maximum_x, .y = minimum_y, .z = minimum_z},
        {.x = minimum_x, .y = maximum_y, .z = minimum_z},
        {.x = minimum_x, .y = maximum_y, .z = maximum_z},
        {.x = maximum_x, .y = maximum_y, .z = maximum_z},
        {.x = maximum_x, .y = maximum_y, .z = minimum_z},
    }};
    auto const add_corner = [this, &corners](std::size_t corner, float u, float v) {
        texture_coordinate = {.x = u, .y = v};
        add_vertex(corners[corner]);
    };
    set_default_material(material);
    if (!open_ends) {
        normal = {.x = -1, .y = 0, .z = 0};
        add_corner(0, end_u, end_v_end);
        add_corner(1, end_u_end, end_v_end);
        add_corner(5, end_u_end, end_v);
        add_corner(4, end_u, end_v);
        add_quad_of_last_vertices(nullptr);
    }
    normal = {.x = 0, .y = 0, .z = 1};
    add_corner(5, side_u, side_v);
    add_corner(1, side_u, side_v_end);
    add_corner(2, side_u_end, side_v_end);
    add_corner(6, side_u_end, side_v);
    add_quad_of_last_vertices(nullptr);
    if (!open_ends) {
        normal = {.x = 1, .y = 0, .z = 0};
        add_corner(6, end_u, end_v);
        add_corner(2, end_u, end_v_end);
        add_corner(3, end_u_end, end_v_end);
        add_corner(7, end_u_end, end_v);
        add_quad_of_last_vertices(nullptr);
    }
    auto const top_v = static_cast<float>(top_random_v);
    auto const top_v_end = depth + top_v;
    auto const top_u = static_cast<float>(top_random_u);
    auto const top_u_end = width + top_u;
    normal = {.x = 0, .y = 1, .z = 0};
    add_corner(4, top_u, top_v);
    add_corner(5, top_u, top_v_end);
    add_corner(6, top_u_end, top_v_end);
    add_corner(7, top_u_end, top_v);
    add_quad_of_last_vertices(nullptr);
    normal = {.x = 0, .y = 0, .z = -1};
    add_corner(7, side_u, side_v);
    add_corner(3, side_u, side_v_end);
    add_corner(0, side_u_end, side_v_end);
    add_corner(4, side_u_end, side_v);
    add_quad_of_last_vertices(nullptr);
    set_default_material(nullptr);
}
}
