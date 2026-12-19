#include "nolimits/background_models.hpp"

#include "engine/face_list.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vertex.hpp"
#include "nolimits/background.hpp"
#include "nolimits/background_generator.hpp"
#include "nolimits/background_recreation.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::int32_t GRID_SIZE = 13;
constexpr std::size_t GRID_CELL_COUNT = 169;
constexpr auto ONE_THIRD = 0.33333334f;

using MeshReferences = std::array<engine::IntrusivePointer<engine::StandardMesh>, GRID_CELL_COUNT>;

}

std::int32_t BackgroundGenerator::grid_coordinate(float folded) {
    auto const scaled = (folded + 1.0f) * 0.5f * 13.0f;
    auto const cell = engine::saturating_truncation(std::floor(scaled));
    auto const limited = cell < GRID_SIZE - 1 ? cell : GRID_SIZE - 1;
    return limited > 0 ? limited : 0;
}

void BackgroundGenerator::add_plants(engine::JobState*, engine::Model* scene_model) {
    if (!scene_model->has_meshes()) {
        return;
    }
    auto base = scene_model->mesh_reference(0);
    MeshReferences meshes;
    for (auto& reference : meshes) {
        reference.reset(new engine::StandardMesh());
    }
    auto const radius = blend_radius;
    engine::IntrusivePointer<engine::RefObject> material;
    auto* const base_mesh = base.get();
    auto const triangle_total =
        static_cast<std::int32_t>(base_mesh->node_container()->triangle_count());
    for (std::int32_t index = 0; index < triangle_total; ++index) {
        std::array<std::int32_t, 3> corners;
        base_mesh->node_container()->triangle(index, corners, &material);
        std::array<engine::Vertex, 3> vertices;
        for (std::size_t corner = 0; corner < 3; ++corner) {
            base_mesh->get_vertex(static_cast<std::uint32_t>(corners[corner]), &vertices[corner]);
        }
        auto const sum_x = vertices[0].position.x + vertices[1].position.x + vertices[2].position.x;
        auto const sum_z = vertices[0].position.z + vertices[1].position.z + vertices[2].position.z;
        auto const folded_x = fold_direction(sum_x * ONE_THIRD / radius);
        auto const folded_z = fold_direction(sum_z * ONE_THIRD / radius);
        auto const cell_x = grid_coordinate(folded_x);
        auto const cell_z = grid_coordinate(folded_z);
        auto* const cell_mesh = meshes[static_cast<std::size_t>(cell_z * GRID_SIZE + cell_x)].get();
        auto const first = cell_mesh->resolve_vertex(vertices[0]);
        auto const second = cell_mesh->resolve_vertex(vertices[1]);
        auto const third = cell_mesh->resolve_vertex(vertices[2]);
        auto const face_total = cell_mesh->node_container()->face_count();
        cell_mesh->resize_node_entries(face_total + 1, true);
        engine::StandardFace const entry(first, second, third, material.get());
        cell_mesh->set_node_entry(face_total, entry);
    }
    for (auto& reference : meshes) {
        auto* const mesh = reference.get();
        if (static_cast<std::int32_t>(mesh->node_container()->triangle_count()) >= 1) {
            scene_model->add_mesh(mesh);
            scene_model->create_mesh_node(mesh);
        }
        reference.reset();
    }
    auto const node_total = static_cast<std::int32_t>(scene_model->node_count());
    for (std::int32_t index = node_total - 1; index >= 0; --index) {
        auto* const node = scene_model->node_at(index);
        if (node->owner != nullptr && node->owner->mesh.get() == base_mesh) {
            scene_model->remove_node(index, 0);
        }
    }
    scene_model->remove_mesh_object(base_mesh);
}
}
