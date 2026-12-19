#pragma once

#include "engine/game_object.hpp"
#include "engine/matrix.hpp"
#include "engine/model.hpp"
#include "engine/node_cache.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

struct MovingObject : GameObject {
    MovingObject(GameObjectFlag const* construction_flags, Model* new_model, MovingObject* new_parent);
    ~MovingObject() override;
    void shrink_to_fit() override;
    virtual bool set_animation_time(double time);
    virtual void const* identifier() const;
    virtual void set_local_frame(Matrix4x3rm<float> const* matrix);

    Matrix4x3rm<float> local_frame;
    MovingObject* parent = nullptr;
    std::vector<IntrusivePointer<MovingObject>> children;
    NodeCache node_cache;
    IntrusivePointer<Model> model;
    IntrusivePointer<NodeRuntimeCacheNode> node_cache_node;

    MovingObject* root_object();
    NodeCache* root_node_cache();
    void attach_node_cache_node(Node* node);
    void add_child(MovingObject* child);
    void set_model(Model* replacement);
};

}
