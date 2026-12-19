#include "engine/moving_camera_object.hpp"

#include <cstdint>
#include <span>
#include <utility>

namespace engine {
namespace {
}

MovingCameraObject::MovingCameraObject(GameObjectFlag const* construction_flags, Model* new_model, MovingObject* new_parent)
    : MovingObject(construction_flags, new_model, new_parent) {}

void MovingCameraObject::set_node(Node* node) {
    node_cache_node.reset();
    if (camera_node.get() != node) {
        camera_node = IntrusivePointer<Node>::retained(node);
    }
    if (node == nullptr || node->camera_transform == nullptr) {
        camera_matrix = Matrix4x3rm<float>::identity();
        return;
    }
    attach_node_cache_node(node);
    node_cache_node->update(0.0);
    node_cache_node->world.invert_affine_into(camera_matrix);
    camera_matrix *= *node->camera_transform;
}

bool MovingCameraObject::set_animation_time(double time) {
    std::uint32_t changed = 0;
    if (node_cache_node != nullptr) {
        changed = node_cache_node->update(time) ? 1u : 0u;
    }
    std::uint32_t children_changed = 0;
    for (auto const& child : children) {
        children_changed |= child->set_animation_time(time) ? 1u : 0u;
    }
    return ((children_changed | changed) & 1) != 0;
}

void const* MovingCameraObject::identifier() const {
    return camera_node.get();
}
}
