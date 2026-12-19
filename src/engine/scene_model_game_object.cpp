#include "engine/scene_model_game_object.hpp"

#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/node_cache.hpp"

namespace engine {

void compute_mesh_world_transform(bool without_node_transform, Model* model, MeshBase* mesh, NodeCache* cache, Matrix4x3rm<float> const* parent_transform,
                                  Matrix4x3rm<float>* transform) {
    *transform = Matrix4x3rm<float>::identity();
    if (model != nullptr && mesh != nullptr && !without_node_transform) {
        auto const node = model->node_of_mesh(mesh);
        if (node.get() != nullptr) {
            auto const runtime = cache->acquire(node.get());
            runtime->update(0.0);
            *transform = runtime->world;
        }
    }
    if (parent_transform != nullptr) {
        auto const product = *parent_transform * *transform;
        *transform = product;
    }
}
}
