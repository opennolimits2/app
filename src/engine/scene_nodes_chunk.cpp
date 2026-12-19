#include "engine/scene_nodes_chunk.hpp"

#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/scene_node_identifiers.hpp"

#include <cstdint>
#include <utility>

namespace engine {
SceneNodesChunk::SceneNodesChunk(Model* new_model, std::uint32_t collect_nodes) {
    model = IntrusivePointer<Model>::retained(new_model);
    camera_cursor = 0;
    light_cursor = 0;
    if (collect_nodes == 0) {
        return;
    }
    auto const count = static_cast<std::int32_t>(model->node_count());
    for (std::int32_t position = 0; position < count; ++position) {
        auto* const node = model->node_at(position);
        identifiers.assign_identifier(node, static_cast<std::uint32_t>(position + 1));
        auto retained = IntrusivePointer<Node>::retained(node);
        if (node->camera_transform != nullptr) {
            camera_nodes.push_back(std::move(retained));
        } else if (node->light != nullptr) {
            light_nodes.push_back(std::move(retained));
        } else if (node->owner != nullptr) {
            mesh_nodes.push_back(std::move(retained));
        } else {
            helper_nodes.push_back(std::move(retained));
        }
    }
}

SceneNodesChunk::~SceneNodesChunk() = default;

std::uint32_t SceneNodesChunk::identifier() const {
    return 0x4e4f4453;
}

void SceneNodesChunk::read_finished(File*) {
    auto const count = static_cast<std::int32_t>(model->node_count());
    for (std::int32_t position = 0; position < count; ++position) {
        auto node = model->node_reference(position);
        auto parent = identifiers.find_parent(node.get());
        if (parent.get() != nullptr) {
            node->set_parent(parent.get());
        } else {
            node->assign_parent(nullptr);
        }
    }
    camera_cursor = 0;
    light_cursor = 0;
}
}
