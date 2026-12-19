#include "nolimits/tree_tool.hpp"

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/matrix.hpp"
#include "engine/model.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vertex.hpp"
#include "nolimits/creation_mesh_template.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/tree_it_mesh_slots.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/scene_object.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
engine::AxisAlignedBoundingBox compute_tree_it_instance_bounds(SceneObjectInstance const* instance, std::int32_t rotation_count) {
    engine::AxisAlignedBoundingBox bounds = {};
    auto* const model = instance->scene_object->archive_model();
    if (rotation_count < 1) {
        return bounds;
    }
    auto const step = static_cast<float>(rotation_count);
    for (std::int32_t index = 0; index != rotation_count; ++index) {
        engine::Matrix4x3rm<float> transform;
        transform.set_rotation_around_y(static_cast<float>(index) / step * engine::radians(360.0f));
        transform *= instance->local_transform;
        engine::AxisAlignedBoundingBox rotated;
        model->compute_bounding_box(&rotated, &transform, 0.0);
        if (index == 0) {
            bounds = rotated;
        } else {
            bounds.merge(rotated);
        }
    }
    return bounds;
}

void add_tree_it_sprite_quad(engine::StandardMesh* mesh, SpriteFacing orientation, std::int32_t mirrored, engine::RefObject* material,
                             float first_minimum, float first_maximum, float second_minimum, float second_maximum, float plane,
                             float scale, float texture_extent) {
    if (first_maximum == first_minimum || second_maximum == second_minimum || orientation < SpriteFacing::positive_x ||
        orientation > SpriteFacing::negative_z) {
        return;
    }
    auto near_x = plane;
    auto near_z = first_maximum;
    auto far_x = plane;
    auto far_z = first_minimum;
    auto normal_x = 1.0f;
    auto normal_z = 0.0f;
    switch (orientation) {
    case SpriteFacing::negative_x:
        normal_x = -1.0f;
        near_z = first_minimum;
        far_z = first_maximum;
        break;
    case SpriteFacing::positive_z:
        normal_x = 0.0f;
        normal_z = 1.0f;
        near_x = first_minimum;
        near_z = plane;
        far_x = first_maximum;
        far_z = plane;
        break;
    case SpriteFacing::negative_z:
        normal_x = 0.0f;
        normal_z = -1.0f;
        near_x = first_maximum;
        near_z = plane;
        far_x = first_minimum;
        far_z = plane;
        break;
    default:
        break;
    }
    auto bottom = second_minimum;
    auto top = second_maximum;
    if (!(scale == 1.0f)) {
        near_x = near_x / scale;
        bottom = bottom / scale;
        near_z = near_z / scale;
        far_x = far_x / scale;
        far_z = far_z / scale;
        top = top / scale;
    }
    auto const first_vertex = mesh->get_vertex_count();
    mesh->resize_vertices(first_vertex + 4, true);
    auto const zero_extent = texture_extent * 0.0f;
    auto const mirrored_extent = mirrored != 0;
    auto const upper_v = mirrored_extent ? 0.0f : 1.0f;
    auto const lower_v = mirrored_extent ? 1.0f : 0.0f;
    auto const near_u = mirrored_extent ? texture_extent : zero_extent;
    auto const far_u = mirrored_extent ? zero_extent : texture_extent;
    engine::Vertex vertex;
    vertex.clear();
    vertex.position.x = near_x;
    vertex.position.y = bottom;
    vertex.position.z = near_z;
    vertex.normal.x = normal_x;
    vertex.normal.y = 0.0f;
    vertex.normal.z = normal_z;
    vertex.texture_coordinates[0].x = near_u;
    vertex.texture_coordinates[0].y = lower_v;
    vertex.color = 0xffffffffu;
    mesh->set_vertex(first_vertex, vertex);
    vertex.position.x = far_x;
    vertex.position.y = bottom;
    vertex.position.z = far_z;
    vertex.texture_coordinates[0].x = far_u;
    vertex.texture_coordinates[0].y = lower_v;
    mesh->set_vertex(first_vertex + 1, vertex);
    vertex.position.x = far_x;
    vertex.position.y = top;
    vertex.position.z = far_z;
    vertex.texture_coordinates[0].x = far_u;
    vertex.texture_coordinates[0].y = upper_v;
    mesh->set_vertex(first_vertex + 2, vertex);
    vertex.position.x = near_x;
    vertex.position.y = top;
    vertex.position.z = near_z;
    vertex.texture_coordinates[0].x = near_u;
    vertex.texture_coordinates[0].y = upper_v;
    mesh->set_vertex(first_vertex + 3, vertex);
    auto* const container = mesh->node_container();
    auto const first_entry = container->face_count();
    mesh->resize_node_entries(first_entry + 2, true);
    engine::StandardFace quad;
    quad.material = engine::IntrusivePointer<engine::RefObject>::retained(material);
    quad.vertices = {first_vertex, first_vertex + 1, first_vertex + 2};
    mesh->set_node_entry(first_entry, quad);
    quad.vertices = {first_vertex, first_vertex + 2, first_vertex + 3};
    mesh->set_node_entry(first_entry + 1, quad);
}
}
