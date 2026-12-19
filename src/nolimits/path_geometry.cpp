#include "nolimits/path_geometry.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/park.hpp"
#include "nolimits/path_texture_coordinates.hpp"
#include "nolimits/terrain.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace nolimits {

void add_outline_vertex(std::vector<PathOutlineVertex>* vertices, engine::Vector3<float> const* position, engine::Vector3<float> const* normal,
                        float scale) {
    auto& vertex = vertices->emplace_back();
    float const scaled_z = normal->z * scale;
    float const z = scaled_z + position->z;
    float const scaled_x = normal->x * scale;
    float const scaled_y = normal->y * scale;
    float const x = scaled_x + position->x;
    float const y = scaled_y + position->y;
    vertex.position.x = x;
    vertex.position.y = y;
    vertex.position.z = z;
    ASSERT(normal->y == 0.0f);
    vertex.normal_x = normal->x;
    vertex.normal_z = normal->z;
}

void add_outline_vertex_at(std::vector<PathOutlineVertex>* vertices, engine::Vector3<float> const* position, engine::Vector3<float> const* normal) {
    auto& vertex = vertices->emplace_back();
    vertex.position = *position;
    ASSERT(normal->y == 0.0f);
    vertex.normal_x = normal->x;
    vertex.normal_z = normal->z;
}

void add_path_cap(CreationMeshBuilder* builder, engine::Vector3<double> const* centre, engine::Vector3<double> const* direction,
                  std::array<float, 2> const* texture_scale, std::array<std::int32_t, 6>* indices, std::vector<PathOutlineVertex>* outline,
                  std::vector<PathOutlineVertex>* opposite_outline, double length, double width) {
    double const scaled_x = direction->x * length;
    double const scaled_y = direction->y * length;
    double const scaled_z = direction->z * length;
    double const minus_x = centre->x - scaled_x;
    double const minus_y = centre->y - scaled_y;
    double const minus_z = centre->z - scaled_z;
    double const plus_x = scaled_x + centre->x;
    double const plus_y = scaled_y + centre->y;
    double const plus_z = scaled_z + centre->z;
    auto const base = builder->vertex_count();
    engine::Vertex vertex;
    vertex.clear();
    vertex.position = {.x = static_cast<float>(minus_x), .y = static_cast<float>(minus_y), .z = static_cast<float>(minus_z)};
    vertex.normal = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    set_flat_texture_coordinates(vertex, *texture_scale);
    builder->add_vertex_from(vertex);
    engine::Vector3<float> const forward = {.x = static_cast<float>(direction->x), .y = static_cast<float>(direction->y),
                                          .z = static_cast<float>(direction->z)};
    engine::Vector3<float> const centre_float = {.x = static_cast<float>(centre->x), .y = static_cast<float>(centre->y), .z = static_cast<float>(centre->z)};
    engine::Vector3<float> const backward = {.x = -forward.x, .y = -forward.y, .z = -forward.z};
    float const half_width = static_cast<float>(width);
    add_outline_vertex(outline, &centre_float, &backward, half_width);
    add_outline_vertex(opposite_outline, &centre_float, &forward, half_width);
    vertex.normal = backward;
    builder->add_vertex_from(vertex);
    lower_texture_coordinates(vertex, *texture_scale);
    builder->add_vertex_from(vertex);
    vertex.position = {.x = static_cast<float>(plus_x), .y = static_cast<float>(plus_y), .z = static_cast<float>(plus_z)};
    vertex.normal = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    set_flat_texture_coordinates(vertex, *texture_scale);
    builder->add_vertex_from(vertex);
    vertex.normal = forward;
    builder->add_vertex_from(vertex);
    lower_texture_coordinates(vertex, *texture_scale);
    builder->add_vertex_from(vertex);
    (*indices)[0] = base + 2;
    (*indices)[1] = base + 1;
    (*indices)[2] = base;
    (*indices)[3] = base + 3;
    (*indices)[4] = base + 4;
    (*indices)[5] = base + 5;
}

void add_cap_faces(CreationMeshBuilder* builder, engine::RefObject* face_material, engine::RefObject* quad_material,
                   std::array<std::int32_t, 6> const* first_indices, std::array<std::int32_t, 6> const* second_indices, bool skip_quads) {
    if (!skip_quads) {
        builder->add_quad((*first_indices)[0], (*first_indices)[1], (*second_indices)[1], (*second_indices)[0], quad_material);
        builder->add_quad((*first_indices)[4], (*first_indices)[5], (*second_indices)[5], (*second_indices)[4], quad_material);
    }
    {
        engine::StandardFace face((*first_indices)[2], (*first_indices)[3], (*second_indices)[3], face_material);
        builder->mesh->add_face(face);
    }
    {
        engine::StandardFace face((*first_indices)[2], (*second_indices)[3], (*second_indices)[2], face_material);
        builder->mesh->add_face(face);
    }
}

}
