#include "nolimits/tunnel_profile.hpp"

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/model.hpp"
#include "engine/scene_model.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace nolimits {

std::int32_t TunnelProfile::point_count() const {
    if (mesh.get() == nullptr) {
        return 0;
    }
    return mesh->get_vertex_count();
}

engine::Vertex* TunnelProfile::point_at(std::int32_t index) const {
    auto* const profile_mesh = mesh.get();
    if (profile_mesh == nullptr) {
        return nullptr;
    }
    auto const count = profile_mesh->get_vertex_count();
    if (index < 0 || count <= index) {
        return nullptr;
    }
    return &profile_mesh->vertices[static_cast<std::uint32_t>(index)];
}

TunnelProfile::TunnelProfile(engine::JobState* job_state, engine::FilePath const* path) {
    if (path->text.empty()) {
        return;
    }
    engine::SceneLoadOptions options;
    engine::FilePath directory;
    path->get_directory(directory);
    auto const scene = engine::load_scene_model(*job_state, *path, directory, &options);
    if (scene.get() != nullptr) {
        auto* const model = scene.get();
        model->merge_meshes();
        if (model->has_meshes()) {
            auto* const first_mesh = model->mesh_at(0);
            auto* const standard_mesh = first_mesh->as_standard_mesh();
            if (standard_mesh != mesh.get()) {
                mesh = engine::IntrusivePointer<engine::StandardMesh>::retained(standard_mesh);
            }
        }
    }
}

TunnelProfile* TunnelProfile::assign(TunnelProfile const* other) {
    if (this == other) {
        return this;
    }
    if (other->mesh.get() == nullptr) {
        mesh.reset();
        return this;
    }
    auto copy = other->mesh->clone();
    std::swap(mesh, copy);
    return this;
}

void TunnelProfile::transform(engine::Vector3<float> const* scale, engine::Vector3<float> const* translation) {
    if (mesh.get() == nullptr) {
        return;
    }
    engine::AxisAlignedBoundingBox box;
    mesh->compute_axis_aligned_bounding_box(&box, nullptr);
    auto matrix = engine::Matrix4x3rm<float>::identity();
    matrix.translate_locally(translation->x, translation->y, translation->z);
    for (auto& row : matrix.rows) {
        row[0] = scale->x * row[0];
        row[1] = scale->y * row[1];
        row[2] = scale->z * row[2];
    }
    matrix.translate_locally(-box.center.x, -box.center.y, -box.center.z);
    engine::Matrix4x3rm<float> normal_matrix;
    matrix.normal_matrix_into(normal_matrix);
    mesh->transform_vertices(&matrix, &normal_matrix);
}

engine::Vector3<float> TunnelProfile::bounds_size() const {
    if (mesh.get() == nullptr) {
        return {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    }
    engine::AxisAlignedBoundingBox box;
    mesh->compute_axis_aligned_bounding_box(&box, nullptr);
    return {.x = (box.center.x + box.half_extents.x) - (box.center.x - box.half_extents.x),
            .y = (box.center.y + box.half_extents.y) - (box.center.y - box.half_extents.y),
            .z = (box.center.z + box.half_extents.z) - (box.center.z - box.half_extents.z)};
}

void TunnelProfile::add_to_model(engine::Model* model) {
    if (mesh.get() == nullptr) {
        return;
    }
    model->add_mesh(mesh.get());
    {
        auto const node = model->create_mesh_node(mesh.get());
    }
    mesh.reset();
}

void transform_tunnel_vertex(engine::Vertex* vertex, engine::Matrix4x3rm<float> const* matrix) {
    engine::Matrix4x3rm<float> normal_matrix;
    matrix->normal_matrix_into(normal_matrix);
    engine::Vector3<float> transformed;
    engine::transform_point_matrix4x3rm_dispatched(*matrix, vertex->position, transformed);
    vertex->position = transformed;
    engine::transform_point_matrix4x3rm_dispatched(normal_matrix, vertex->normal, transformed);
    auto const length = std::sqrt(transformed.z * transformed.z + (transformed.x * transformed.x + transformed.y * transformed.y));
    if (length < 0x1p-22f) {
        vertex->normal.x = 0;
        vertex->normal.y = 0;
        vertex->normal.z = 0;
        return;
    }
    auto const inverse_length = 1.0f / length;
    vertex->normal.x = transformed.x * inverse_length;
    vertex->normal.y = transformed.y * inverse_length;
    vertex->normal.z = transformed.z * inverse_length;
}

}
