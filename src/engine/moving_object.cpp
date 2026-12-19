#include "engine/moving_object.hpp"

#include "engine/allege.hpp"
#include "engine/game_object.hpp"
#include "engine/moving_mesh_object.hpp"

#include <cstdint>
#include <new>
#include <span>
#include <stdexcept>
#include <utility>

namespace engine {
void MovingObject::set_local_frame(Matrix4x3rm<float> const* matrix) {
    local_frame = *matrix;
    for (auto const& child : children) {
        child->set_local_frame(matrix);
    }
    set_world(*matrix, false);
}

namespace {

void check_parent(bool child_object, MovingObject const* parent) {
    if (child_object) {
        if (parent == nullptr) {
            Tools::intern_error("parent moving-object not specified for child-object");
        }
        return;
    }
    if (parent != nullptr) {
        Tools::intern_error("parent moving-object specified for non-child-object");
    }
}
}

void MovingObject::set_model(Model* replacement) {
    if (replacement != model.get()) {
        model = IntrusivePointer<Model>::retained(replacement);
    }
}

MovingObject::MovingObject(GameObjectFlag const* construction_flags, Model* new_model, MovingObject* new_parent)
    : GameObject(*construction_flags) {
    model = IntrusivePointer<Model>::retained(new_model);
    check_parent(has_flag(*construction_flags, GameObjectFlag::child_object), new_parent);
    flags |= GameObjectFlag::moving_object;
    parent = new_parent;
    local_frame = Matrix4x3rm<float>::identity();
}

MovingObject::~MovingObject() {
    while (!children.empty()) {
        auto* const child = children.back().get();
        if (child != nullptr && dynamic_cast<MovingMeshObject*>(child) != nullptr) {
            GameObject::remove_child(child);
        }
        children.pop_back();
    }
    ASSERT(!has_flag(flags, GameObjectFlag::child_object) || node_cache.first == nullptr);
}

MovingObject* MovingObject::root_object() {
    if (!has_flag(flags, GameObjectFlag::child_object)) {
        return this;
    }
    auto* ancestor = parent;
    if (ancestor == nullptr) {
        Tools::intern_error("Parent not specified for child object");
    }
    auto* root = ancestor;
    while ((ancestor = ancestor->parent) != nullptr) {
        root = ancestor;
    }
    ASSERT(!has_flag(root->flags, GameObjectFlag::child_object));
    return root;
}

NodeCache* MovingObject::root_node_cache() {
    return &root_object()->node_cache;
}

void MovingObject::attach_node_cache_node(Node* node) {
    auto* const root = root_object();
    node_cache_node = root->node_cache.acquire(node);
}

void MovingObject::add_child(MovingObject* child) {
    children.push_back(IntrusivePointer<MovingObject>::retained(child));
    if (child == nullptr) {
        return;
    }
    if (dynamic_cast<MovingMeshObject*>(child) != nullptr) {
        GameObject::add_child(child);
    }
}

bool MovingObject::set_animation_time(double time) {
    std::uint32_t changed = 0;
    for (auto const& child : children) {
        changed |= child->set_animation_time(time) ? 1u : 0u;
    }
    return (changed & 1) != 0;
}

void const* MovingObject::identifier() const {
    return nullptr;
}

void MovingObject::shrink_to_fit() {
    GameObject::shrink_to_fit();
    children.shrink_to_fit();
}
}
