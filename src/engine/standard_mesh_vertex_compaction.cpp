#include "engine/allege.hpp"
#include "engine/face_list.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/scene_model.hpp"
#include "engine/standard_mesh.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

std::size_t count_scene_model_triangles(Model* model, std::int32_t detail_level) {
    std::size_t total = 0;
    if (detail_level != 0) {
        for (auto const& node : model->nodes) {
            auto* const owner = node->owner.get();
            if (owner == nullptr) {
                continue;
            }
            auto* const mesh = owner->mesh.get();
            if (mesh == nullptr) {
                continue;
            }
            auto* const container = mesh->node_container();
            total += container->triangle_count();
        }
        return total;
    }
    for (auto const& object : model->meshes) {
        auto* const container = object->node_container();
        total += container->triangle_count();
    }
    return total;
}
}
